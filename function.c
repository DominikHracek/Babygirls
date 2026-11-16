// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

#include "parser.h"
#include "scanner.h"
#include "symtable.h"
#include <stdlib.h>
#include <string.h>

static int is_line_end(Token *token) { return token->type == T_LF; }

int parse_function(Parser *self, int is_main, AstPart *ast_part) {
    short function_indent = self->indent;
    Token fn_ident;
    if (expect_token(self, T_IDENTIFIER, &fn_ident) != 0) {
        return 1;
    }
    char *name = strdup(fn_ident.value);
    free_token(&fn_ident);
    if (name == NULL) {
        return 1;
    }
    DataType *fn_data_type;
    if (read_data_type(self, &fn_data_type) != 0) {
        free(name);
        return 1;
    }
    if (fn_data_type != NULL) {
        free(fn_data_type);
        free(name);
        return 1;
    }

    Token open_paren;
    if (expect_token(self, T_LEFT_PAREN, &open_paren) != 0) {
        free(name);
        return 1;
    }
    free_token(&open_paren);

    FunctionSignatureArguments args = {
        .items = NULL, .length = 0, .capacity = 0};
    while (1) {
        Token next;
        if (next_token(self, &next) != 0) {
            free_function_signature_arguments(&args);
            free(name);
            return 1;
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
            free_function_signature_arguments(&args);
            free(name);
            return 1;
        }
        char *arg_name = strdup(next.value);
        free_token(&next);
        if (arg_name == NULL) {
            free_function_signature_arguments(&args);
            free(name);
            return 1;
        }

        Token colon;
        if (expect_token(self, T_COLON, &colon) != 0) {
            free(arg_name);
            free_function_signature_arguments(&args);
            free(name);
            return 1;
        }
        free_token(&colon);

        Token type_token;
        if (next_token(self, &type_token) != 0) {
            free(arg_name);
            free_function_signature_arguments(&args);
            free(name);
            return 1;
        }
        DataType data_type;
        int type_status = data_type_from_token(&type_token, &data_type);
        free_token(&type_token);
        if (type_status != 0) {
            free(arg_name);
            free_function_signature_arguments(&args);
            free(name);
            return 1;
        }

        Token *peeked;
        if (peek_token(self, &peeked) == 0 && peeked->type == T_RIGHT_PAREN) {
            Token close_paren;
            next_token(self, &close_paren);
            free_token(&close_paren);
            free(arg_name);
            break;
        }

        Token comma;
        if (expect_token(self, T_COMMA, &comma) != 0) {
            free(arg_name);
            free_function_signature_arguments(&args);
            free(name);
            return 1;
        }
        int comma_line = comma.line;
        free_token(&comma);
        if (peek_token(self, &peeked) != 0 || peeked->type == T_EOF ||
            (peeked->line == comma_line && peeked->type != T_LF &&
             peeked->type != T_INDENT && peeked->type != T_DEDENT &&
             peeked->type != T_IDENTIFIER)) {
            free(arg_name);
            free_function_signature_arguments(&args);
            free(name);
            return 1;
        }

        FunctionSignatureArgument arg;
        arg.name = arg_name;
        arg.data_type = malloc(sizeof(DataType));
        if (arg.data_type == NULL) {
            free(arg_name);
            free_function_signature_arguments(&args);
            free(name);
            return 1;
        }
        *arg.data_type = data_type;
        if (function_signature_arguments_push(&args, arg) != 0) {
            free(arg.data_type);
            free(arg_name);
            free_function_signature_arguments(&args);
            free(name);
            return 1;
        }
    }

    DataType return_type = DataType_Unit;
    Token next;
    if (next_token(self, &next) != 0) {
        free_function_signature_arguments(&args);
        free(name);
        return 1;
    }
    if (next.type == T_EOF) {
        free_token(&next);
        return_type = DataType_Unit;
    } else if (next.type == T_COLON) {
        free_token(&next);

        Token type_token;
        if (next_token(self, &type_token) != 0) {
            free_function_signature_arguments(&args);
            free(name);
            return 1;
        }
        DataType data_type;
        int type_status = data_type_from_token(&type_token, &data_type);
        free_token(&type_token);
        if (type_status != 0) {
            free_function_signature_arguments(&args);
            free(name);
            return 1;
        }

        Token equal;
        if (expect_token(self, T_EQUALS, &equal) != 0) {
            free_function_signature_arguments(&args);
            free(name);
            return 1;
        }
        free_token(&equal);
        return_type = data_type;
    } else if (next.type == T_EQUALS) {
        free_token(&next);
        return_type = DataType_Unit;
    } else {
        free_token(&next);
        free_function_signature_arguments(&args);
        free(name);
        return 1;
    }

    FunctionSignature signature;
    signature.is_main = is_main;
    signature.indent = function_indent;
    signature.name = name;
    signature.args = args;
    signature.return_type = return_type;

    Symbol *function_symbol;
    if (symbol_from_function_signature(&signature, &function_symbol) != 0) {
        free_function_signature(&signature);
        return 1;
    }
    if (symtable_insert(self->symtable, function_symbol) != 0) {
        free_function_signature(&signature);
        return 1;
    }

    Ast body = {.parts = NULL, .length = 0, .capacity = 0};
    Token *peeked;
    if (peek_token(self, &peeked) != 0) {
        free_function_signature(&signature);
        return 1;
    }
    if (peeked->type == T_LF) {
        Token end_of_statement;
        next_token(self, &end_of_statement);
        free_token(&end_of_statement);
        if (expect_indent(self) != 0) {
            free_function_signature(&signature);
            return 1;
        }

        while (function_indent < self->indent) {
            Token body_token;
            if (next_token(self, &body_token) != 0) {
                break;
            }
            if (body_token.type == T_EOF) {
                free_token(&body_token);
                break;
            }

            AstPart function_body;
            int body_status = parse_unknown(self, &body_token, &function_body);
            free_token(&body_token);
            if (body_status == 2) {
                if (function_indent >= self->indent) {
                    break;
                }
                continue;
            }
            if (body_status != 0) {
                free_ast_vec(&body);
                free_function_signature(&signature);
                return 1;
            }
            if (ast_vec_push(&body, function_body) != 0) {
                free_ast_part(&function_body);
                free_ast_vec(&body);
                free_function_signature(&signature);
                return 1;
            }
        }
    } else {
        ArithmeticPart right_side;
        if (parse_arithmetics(self, NULL, OPEN_PAREN_PRECEDENCE, is_line_end,
                              &right_side) != 0) {
            free_function_signature(&signature);
            return 1;
        }
        AstPart one_liner;
        one_liner.tag = Statement;
        one_liner.Statement.left_side = NULL;
        one_liner.Statement.right_side = right_side;
        if (ast_vec_push(&body, one_liner) != 0) {
            free_ast_part(&one_liner);
            free_ast_vec(&body);
            free_function_signature(&signature);
            return 1;
        }

        Token end_of_statement;
        if (expect_token(self, T_LF, &end_of_statement) != 0) {
            free_ast_vec(&body);
            free_function_signature(&signature);
            return 1;
        }
        free_token(&end_of_statement);
        if (peek_token(self, &peeked) != 0 || peeked->type == T_INDENT) {
            free_ast_vec(&body);
            free_function_signature(&signature);
            return 1;
        }
    }

    ast_part->tag = Function;
    ast_part->Function.signature = signature;
    ast_part->Function.body = body;
    return 0;
}
