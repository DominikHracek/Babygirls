// strdup pro praci s clang misto gcc
#define _POSIX_C_SOURCE 200809L

/**
 * @file function.c
 * @author Dominik Hráček <xhraced00>
 * @brief Parser pro definici funkci
 *
 * Parsuje signature funkce, tedy jmeno, parametry a return typ, a telo funkce
 */

#include "errors.h"
#include "parser.h"
#include "scanner.h"
#include "symtable.h"
#include <stdlib.h>
#include <string.h>

/**
 * @brief Zkontroluje jestli je token EOL
 *
 * @param token Token na kontrolu
 * @return Nenula pokud je token EOL
 */
static int is_line_end(Token *token) {
    return token->type == T_LF || token->type == T_SEMICOLON;
}

/**
 * @brief Prida parameter funkce do vektoru parameteru
 *
 * @param args Vektor parametru kam pridat parameter
 * @param name Nazev parametru
 * @param data_type Data typ parametru
 * @return INTERNAL_ERROR pokud pamet nemuze byt alokovana, jinak 0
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
 * @brief Sestaví všechny parametry signature funkce, včetně
 * závorek.
 *
 * Parametry mohou být rozprostřeny na více řádků a poslední
 * parametr může být následován závěrečnou čárkou.
 *
 * @param self Parser
 * @param args Sestavené parametry
 * @return 0 při úspěchu,
 * LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR nebo INTERNAL_ERROR v
 * případě chyby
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
        int type_status;
        // Any is allowed only as a parameter type
        if (type_token.type == T_IDENTIFIER &&
            strcmp(type_token.value, "Any") == 0) {
            data_type = DataType_Any;
            type_status = 0;
        } else {
            type_status = data_type_from_token(&type_token, &data_type);
        }
        free_token(&type_token);
        if (type_status != 0) {
            free(arg_name);
            return type_status;
        }

        Token *peeked;
        if (peek_token(self, &peeked) != 0) {
            free(arg_name);
            return LEXICAL_ANALYSIS_ERROR;
        }
        if (peeked->type == T_RIGHT_PAREN) {
            Token close_paren;
            if (next_token(self, &close_paren) != 0) {
                free(arg_name);
                return LEXICAL_ANALYSIS_ERROR;
            }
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
 * @brief Sestaví to, co následuje za parametry signature funkce
 *
 * Jde buď o `: DataType =`, nebo pouze o `=` kdy funkce vrací Unit
 *
 * @param self Parser
 * @param return_type Sestavený return typ alokovaný na heapu, NULL pokud
 * se má odvodit (chybí `: DataType`)
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR nebo SYNTACTIC_ANALYSIS_ERROR
 * v případě chyby
 */
static int parse_return_type(Parser *self, DataType **return_type) {
    int status;
    *return_type = NULL;
    Token next;
    if (next_token(self, &next) != 0) {
        return LEXICAL_ANALYSIS_ERROR;
    }
    if (next.type == T_EOF) {
        free_token(&next);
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
        *return_type = malloc(sizeof(DataType));
        if (*return_type == NULL) {
            return INTERNAL_ERROR;
        }
        **return_type = data_type;
    } else if (next.type == T_EQUALS) {
        free_token(&next);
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
        Token *peeked;
        if (peek_token(self, &peeked) != 0) {
            return LEXICAL_ANALYSIS_ERROR;
        }
        if (peeked->type == T_LF) {
            Token optional_new_line;
            if (next_token(self, &optional_new_line) != 0) {
                return LEXICAL_ANALYSIS_ERROR;
            }
            free_token(&optional_new_line);
        }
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

    DataType *return_type;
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
        status = parse_arithmetics(self, NULL, is_line_end, &right_side);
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
    Token line_feed;
    status = expect_token(self, T_LF, &line_feed);
    if (status != 0) {
        free_function_signature(&signature);
        return status;
    }
    free_token(&line_feed);
    Token indent_token;
    status = expect_token(self, T_INDENT, &indent_token);
    if (status != 0) {
        free_function_signature(&signature);
        return status;
    }
    free_token(&indent_token);
    self->indent += 1;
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
