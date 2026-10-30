// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

#include "debug.h"
#include "hashtable.h"
#include "parser.h"
#include "scanner.h"
#include <stdlib.h>
#include <string.h>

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

    FunctionArguments args = {.items = NULL, .length = 0, .capacity = 0};
    while (1) {
        Token next;
        if (next_token(self, &next) != 0) {
            free_function_arguments(&args);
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
        if (next.type != T_IDENTIFIER) {
            free_token(&next);
            free_function_arguments(&args);
            free(name);
            return 1;
        }
        char *arg_name = strdup(next.value);
        free_token(&next);
        if (arg_name == NULL) {
            free_function_arguments(&args);
            free(name);
            return 1;
        }

        Token colon;
        if (expect_token(self, T_COLON, &colon) != 0) {
            free(arg_name);
            free_function_arguments(&args);
            free(name);
            return 1;
        }
        free_token(&colon);

        Token type_token;
        if (next_token(self, &type_token) != 0) {
            free(arg_name);
            free_function_arguments(&args);
            free(name);
            return 1;
        }
        DataType *data_type = malloc(sizeof(DataType));
        if (data_type == NULL) {
            free_token(&type_token);
            free(arg_name);
            free_function_arguments(&args);
            free(name);
            return 1;
        }
        int type_status = data_type_from_token(&type_token, data_type);
        free_token(&type_token);
        if (type_status != 0) {
            free(data_type);
            free(arg_name);
            free_function_arguments(&args);
            free(name);
            return 1;
        }

        Token *peeked;
        if (peek_token(self, &peeked) == 0 && peeked->type == T_COMMA) {
            Token comma;
            next_token(self, &comma);
            free_token(&comma);

            Token skipped;
            if (next_token(self, &skipped) == 0) {
                free_token(&skipped);
            }
        }

        HashtableEntry *entry = malloc(sizeof(HashtableEntry));
        if (entry == NULL) {
            free(data_type);
            free(arg_name);
            free_function_arguments(&args);
            free(name);
            return 1;
        }
        entry->mut = 0;
        entry->name = strdup(arg_name);
        if (entry->name == NULL) {
            free(entry);
            free(data_type);
            free(arg_name);
            free_function_arguments(&args);
            free(name);
            return 1;
        }
        entry->indent = self->indent;
        if (create_unknown_variable_value(data_type, &entry->data_type) != 0) {
            free(entry->name);
            free(entry);
            free(data_type);
            free(arg_name);
            free_function_arguments(&args);
            free(name);
            return 1;
        }
        hashtable_insert(&self->hash_table, entry);

        FunctionArgument arg;
        arg.type = T_IDENTIFIER;
        arg.name = arg_name;
        arg.data_type = data_type;
        if (function_arguments_push(&args, arg) != 0) {
            free(data_type);
            free(arg_name);
            free_function_arguments(&args);
            free(name);
            return 1;
        }
    }

    DataType *return_type = NULL;
    Token next;
    if (next_token(self, &next) != 0) {
        free_function_arguments(&args);
        free(name);
        return 1;
    }
    if (next.type == T_EOF) {
        free_token(&next);
    } else if (next.type == T_COLON) {
        free_token(&next);

        Token type_token;
        if (next_token(self, &type_token) != 0) {
            free_function_arguments(&args);
            free(name);
            return 1;
        }
        DataType data_type;
        int type_status = data_type_from_token(&type_token, &data_type);
        free_token(&type_token);
        if (type_status != 0) {
            free_function_arguments(&args);
            free(name);
            return 1;
        }

        Token equal;
        if (expect_token(self, T_EQUALS, &equal) != 0) {
            free_function_arguments(&args);
            free(name);
            return 1;
        }
        free_token(&equal);
        return_type = malloc(sizeof(DataType));
        if (return_type == NULL) {
            free_function_arguments(&args);
            free(name);
            return 1;
        }
        *return_type = data_type;
    } else if (next.type == T_EQUALS) {
        free_token(&next);
    } else {
        free_token(&next);
        free_function_arguments(&args);
        free(name);
        return 1;
    }

    FunctionSignature signature;
    signature.is_main = is_main;
    signature.indent = function_indent;
    signature.name = name;
    signature.return_type = return_type;
    if (args.length == 0) {
        free_function_arguments(&args);
        signature.args = NULL;
    } else {
        signature.args = malloc(sizeof(FunctionArguments));
        if (signature.args == NULL) {
            free_function_arguments(&args);
            free(name);
            free(return_type);
            return 1;
        }
        *signature.args = args;
    }

    HashtableEntry *function_entry = malloc(sizeof(HashtableEntry));
    if (function_entry == NULL) {
        free_function_signature(&signature);
        return 1;
    }
    function_entry->mut = 0;
    function_entry->name = strdup(name);
    if (function_entry->name == NULL) {
        free(function_entry);
        free_function_signature(&signature);
        return 1;
    }
    if (create_unknown_variable_value(return_type,
                                      &function_entry->data_type) != 0) {
        free(function_entry->name);
        free(function_entry);
        free_function_signature(&signature);
        return 1;
    }
    function_entry->indent = function_indent;
    hashtable_insert(&self->hash_table, function_entry);

    Token end_of_statement;
    if (expect_token(self, T_LF, &end_of_statement) != 0) {
        free_function_signature(&signature);
        return 1;
    }
    free_token(&end_of_statement);
    if (expect_indent(self) != 0) {
        free_function_signature(&signature);
        return 1;
    }

    Ast body = {.parts = NULL, .length = 0, .capacity = 0};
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

    ast_part->tag = Function;
    ast_part->Function.signature = signature;
    ast_part->Function.body = body;
    return 0;
}
