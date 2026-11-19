// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

/**
 * @file function.c
 * @brief Parser of function definitions.
 *
 * Parses the signature of a function, i.e. its name, parameters and return
 * type, and its body.
 */

#include "errors.h"
#include "parser.h"
#include "scanner.h"
#include "symtable.h"
#include <stdlib.h>
#include <string.h>

/**
 * @brief Checks whether a token is the end of a line.
 *
 * @param token The token to check
 * @return Non-zero if the token is the end of a line
 */
static int is_line_end(Token *token) { return token->type == T_LF; }

/**
 * @brief Pushes a parameter into the parameters of a function signature.
 *
 * @param args The parameters to push into
 * @param name Name of the parameter, owned by `args` on success, freed on
 * failure
 * @param data_type Data type of the parameter, which is copied
 * @return 0 on success, INTERNAL_ERROR if memory could not be allocated
 */
static int push_argument(FunctionSignatureArguments *args, char *name,
                         DataType data_type) {
    FunctionSignatureArgument arg;
    arg.name = name;
    arg.data_type = malloc(sizeof(DataType));
    if (arg.data_type == NULL) {
        free(name);
        return INTERNAL_ERROR;
    }
    *arg.data_type = data_type;
    if (function_signature_arguments_push(args, arg) != 0) {
        free(arg.data_type);
        free(name);
        return INTERNAL_ERROR;
    }
    return 0;
}

/**
 * @brief Parses all parameters of a function signature, including the
 * parentheses.
 *
 * The parameters can be spread over multiple lines and the last one can be
 * followed by a trailing comma.
 *
 * @param self The parser
 * @param args The parsed parameters, owned by the caller. On error it may be
 * partially filled and the caller still has to free it.
 * @return 0 on success, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR or
 * INTERNAL_ERROR on error
 */
static int parse_parameters(Parser *self, FunctionSignatureArguments *args) {
    int status;
    Token open_paren;
    status = expect_token(self, T_LEFT_PAREN, &open_paren);
    if (status != 0) {
        return status;
    }
    free_token(&open_paren);

    while (1) {
        Token next;
        if (next_token(self, &next) != 0) {
            return LEXICAL_ANALYSIS_ERROR;
        }
        if (next.type == T_EOF) {
            free_token(&next);
            break;
        }
        if (next.type == T_RIGHT_PAREN) {
            free_token(&next);
            break;
        }
        if (next.type == T_LF || next.type == T_INDENT ||
            next.type == T_DEDENT) {
            free_token(&next);
            continue;
        }
        if (next.type != T_IDENTIFIER) {
            free_token(&next);
            return SYNTACTIC_ANALYSIS_ERROR;
        }
        char *arg_name = strdup(next.value);
        free_token(&next);
        if (arg_name == NULL) {
            return INTERNAL_ERROR;
        }

        Token colon;
        status = expect_token(self, T_COLON, &colon);
        if (status != 0) {
            free(arg_name);
            return status;
        }
        free_token(&colon);

        Token type_token;
        if (next_token(self, &type_token) != 0) {
            free(arg_name);
            return LEXICAL_ANALYSIS_ERROR;
        }
        DataType data_type;
        int type_status = data_type_from_token(&type_token, &data_type);
        free_token(&type_token);
        if (type_status != 0) {
            free(arg_name);
            return type_status;
        }

        Token *peeked;
        if (peek_token(self, &peeked) == 0 && peeked->type == T_RIGHT_PAREN) {
            Token close_paren;
            next_token(self, &close_paren);
            free_token(&close_paren);
            if (push_argument(args, arg_name, data_type) != 0) {
                return INTERNAL_ERROR;
            }
            break;
        }

        Token comma;
        status = expect_token(self, T_COMMA, &comma);
        if (status != 0) {
            free(arg_name);
            return status;
        }
        int comma_line = comma.line;
        free_token(&comma);
        if (peek_token(self, &peeked) != 0) {
            free(arg_name);
            return LEXICAL_ANALYSIS_ERROR;
        }
        if (peeked->type == T_EOF ||
            (peeked->line == comma_line && peeked->type != T_LF &&
             peeked->type != T_INDENT && peeked->type != T_DEDENT &&
             peeked->type != T_IDENTIFIER)) {
            free(arg_name);
            return SYNTACTIC_ANALYSIS_ERROR;
        }

        if (push_argument(args, arg_name, data_type) != 0) {
            return INTERNAL_ERROR;
        }
    }
    return 0;
}

/**
 * @brief Parses what follows the parameters of a function signature.
 *
 * That is either `: DataType =` or only `=`, in which case the function
 * returns Unit.
 *
 * @param self The parser
 * @param return_type The parsed return type
 * @return 0 on success, LEXICAL_ANALYSIS_ERROR or SYNTACTIC_ANALYSIS_ERROR on
 * error
 */
static int parse_return_type(Parser *self, DataType *return_type) {
    int status;
    Token next;
    if (next_token(self, &next) != 0) {
        return LEXICAL_ANALYSIS_ERROR;
    }
    if (next.type == T_EOF) {
        free_token(&next);
        *return_type = DataType_Unit;
    } else if (next.type == T_COLON) {
        free_token(&next);

        Token type_token;
        if (next_token(self, &type_token) != 0) {
            return LEXICAL_ANALYSIS_ERROR;
        }
        DataType data_type;
        int type_status = data_type_from_token(&type_token, &data_type);
        free_token(&type_token);
        if (type_status != 0) {
            return type_status;
        }

        Token equal;
        status = expect_token(self, T_EQUALS, &equal);
        if (status != 0) {
            return status;
        }
        free_token(&equal);
        *return_type = data_type;
    } else if (next.type == T_EQUALS) {
        free_token(&next);
        *return_type = DataType_Unit;
    } else {
        free_token(&next);
        return SYNTACTIC_ANALYSIS_ERROR;
    }
    return 0;
}

int parse_function(Parser *self, int is_main, AstPart *ast_part) {
    int status;
    if (is_main) {
        Token def_token;
        self->main_found += 1;
        status = expect_keyword(self, KW_def, &def_token);
        if (status != 0) {
            return status;
        }
        free_token(&def_token);
    }
    Token fn_ident;
    status = expect_token(self, T_IDENTIFIER, &fn_ident);
    if (status != 0) {
        return status;
    }
    char *name = strdup(fn_ident.value);
    free_token(&fn_ident);
    if (name == NULL) {
        return INTERNAL_ERROR;
    }
    DataType *fn_data_type;
    status = read_data_type(self, &fn_data_type);
    if (status != 0) {
        free(name);
        return status;
    }
    if (fn_data_type != NULL) {
        free(fn_data_type);
        free(name);
        return SYNTACTIC_ANALYSIS_ERROR;
    }

    FunctionSignatureArguments args = {
        .items = NULL, .length = 0, .capacity = 0};
    status = parse_parameters(self, &args);
    if (status != 0) {
        free_function_signature_arguments(&args);
        free(name);
        return status;
    }

    DataType return_type;
    status = parse_return_type(self, &return_type);
    if (status != 0) {
        free_function_signature_arguments(&args);
        free(name);
        return status;
    }

    FunctionSignature signature;
    signature.is_main = is_main;
    signature.name = name;
    signature.args = args;
    signature.return_type = return_type;

    Symbol *function_symbol;
    if (symbol_from_function_signature(&signature, &function_symbol) != 0) {
        free_function_signature(&signature);
        return INTERNAL_ERROR;
    }
    status = symtable_insert(self->symtable, function_symbol);
    if (status != 0) {
        free_function_signature(&signature);
        return status;
    }

    Token *peeked;
    if (peek_token(self, &peeked) != 0) {
        free_function_signature(&signature);
        return LEXICAL_ANALYSIS_ERROR;
    }
    if (peeked->type != T_LF) {
        Ast body = {.parts = NULL, .length = 0, .capacity = 0};
        ArithmeticPart right_side;
        status = parse_arithmetics(self, NULL, OPEN_PAREN_PRECEDENCE,
                                   is_line_end, &right_side);
        if (status != 0) {
            free_function_signature(&signature);
            return status;
        }
        AstPart one_liner;
        one_liner.tag = Statement;
        one_liner.Statement.left_side = NULL;
        one_liner.Statement.right_side = right_side;
        if (ast_vec_push(&body, one_liner) != 0) {
            free_ast_part(&one_liner);
            free_ast_vec(&body);
            free_function_signature(&signature);
            return INTERNAL_ERROR;
        }

        ast_part->tag = Function;
        ast_part->Function.signature = signature;
        ast_part->Function.body = body;
        return 0;
    }

    short function_indent = self->indent;
    Ast body;
    status = parse_body(self, function_indent, &body);
    if (status != 0) {
        free_function_signature(&signature);
        return status;
    }

    ast_part->tag = Function;
    ast_part->Function.signature = signature;
    ast_part->Function.body = body;
    return 0;
}
