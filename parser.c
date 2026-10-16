// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

#include "parser.h"
#include "scanner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int init_parser(Parser *self) {
    AstPart *ast_part = malloc(sizeof(AstPart) * 8);
    if (ast_part == NULL) {
        return 1;
    }
    self->ast.length = 0;
    self->ast.capacity = 8;
    self->ast.parts = ast_part;
    self->has_peeked = 0;
    return 0;
}

void free_parser(Parser *self) {
    free_ast_vec(&self->ast);
    if (self->has_peeked && self->peeked_status == 0) {
        free_token(&self->peeked);
    }
}

int ast_push(Parser *self, AstPart astpart) {
    if (self->ast.length >= self->ast.capacity) {
        printf("%d - %d\n", self->ast.length, self->ast.capacity);
        int new_capacity = self->ast.capacity * 2;
        AstPart *new_parser =
            realloc(self->ast.parts, new_capacity * sizeof(AstPart));
        if (new_parser == NULL) {
            return 1;
        }
        self->ast.parts = new_parser;
        self->ast.capacity = new_capacity;
    }
    self->ast.parts[self->ast.length] = astpart;
    self->ast.length += 1;
    return 0;
}

int next_token(Parser *self, Token *token) {
    if (self->has_peeked) {
        *token = self->peeked;
        self->has_peeked = 0;
        return self->peeked_status;
    }
    if (get_next_token(token) != 0) {
        return 1;
    }
    return 0;
}

int peek_token(Parser *self, Token **token) {
    if (!self->has_peeked) {
        self->peeked_status = 0;
        if (get_next_token(&self->peeked) != 0) {
            self->peeked_status = 1;
        }
        self->has_peeked = 1;
    }
    *token = &self->peeked;
    return self->peeked_status;
}

int data_type_from_token(const Token *token, DataType *data_type) {
    if (token->type != T_KEY_WORD) {
        return 1;
    }
    switch (token->keyword) {
    case KW_Unit:
        *data_type = Unit;
        return 0;
    case KW_Int:
        *data_type = Int;
        return 0;
    case KW_Double:
        *data_type = Double;
        return 0;
    case KW_String:
        *data_type = String;
        return 0;
    default:
        return 1;
    }
}

int function_arguments_push(FunctionArguments *self,
                            FunctionArgument argument) {
    if (self->length >= self->capacity) {
        int new_capacity = self->capacity == 0 ? 8 : self->capacity * 2;
        FunctionArgument *new_items =
            realloc(self->items, new_capacity * sizeof(FunctionArgument));
        if (new_items == NULL) {
            return 1;
        }
        self->items = new_items;
        self->capacity = new_capacity;
    }
    self->items[self->length] = argument;
    self->length += 1;
    return 0;
}

void free_ast_vec(Ast *ast) {
    for (int i = 0; i < ast->length; i++) {
        free_ast_part(&ast->parts[i]);
    }
    free(ast->parts);
}

void free_ast_part(AstPart *ast_part) {
    switch (ast_part->tag) {
    case Function:
        free_function_signature(&ast_part->Function.signature);
        free_ast_vec(&ast_part->Function.body);
        break;
    case Import:
        free(ast_part->Import.name);
        break;
    }
}

void free_function_arguments(FunctionArguments *arguments) {
    for (int i = 0; i < arguments->length; i++) {
        free(arguments->items[i].name);
    }
    free(arguments->items);
}

void free_function_signature(FunctionSignature *signature) {
    free(signature->name);
    if (signature->args != NULL) {
        free_function_arguments(signature->args);
        free(signature->args);
    }
    free(signature->return_type);
}

int parse(Parser *self, Ast *ast) {
    AstPart import;
    if (parse_import(self, &import) != 0) {
        return 1;
    }
    if (ast_push(self, import) != 0) {
        free_ast_part(&import);
        return 1;
    }
    return parse_unknown(self, ast);
}

int parse_unknown(Parser *self, Ast *ast) {
    while (1) {
        Token token;
        if (next_token(self, &token) != 0) {
            return 1;
        }
        if (token.type == T_EOF) {
            free_token(&token);
            break;
        }

        switch (token.type) {
        case T_KEY_WORD:
            switch (token.keyword) {
            case KW_import: {
                free_token(&token);
                AstPart import;
                if (parse_import(self, &import) != 0) {
                    return 1;
                }
                if (ast_push(self, import) != 0) {
                    free_ast_part(&import);
                    return 1;
                }
                break;
            }
            case KW_def: {
                free_token(&token);
                AstPart function;
                if (parse_function(self, &function) != 0) {
                    return 1;
                }
                if (ast_push(self, function) != 0) {
                    free_ast_part(&function);
                    return 1;
                }
                break;
            }
            case KW_do:
            case KW_Double:
            case KW_else:
            case KW_if:
            case KW_Int:
            case KW_return:
            case KW_String:
            case KW_then:
            case KW_Unit:
            case KW_val:
            case KW_var:
            case KW_while:
                fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__,
                        __LINE__);
                abort();
            default:
                free_token(&token);
                return 1;
            }
            break;
        case T_DOUBLE:
        case T_IDENTIFIER:
        case T_INTEGER:
        case T_STRING:
        case T_LEFT_PAREN:
        case T_RIGHT_PAREN:
        case T_DOT:
        case T_MULTIPLY:
        case T_COLON:
        case T_SEMICOLON:
        case T_COMMA:
        case T_MINUS:
        case T_PLUS:
        case T_EQUALS:
        case T_GREATER:
        case T_LESS:
        case T_AT:
            fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__, __LINE__);
            abort();
        default:
            free_token(&token);
            return 1;
        }
    }
    fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__, __LINE__);
    abort();
}

int parse_function(Parser *self, AstPart *ast_part) {
    Token fn_ident;
    if (next_token(self, &fn_ident) != 0) {
        return 1;
    }
    if (fn_ident.type != T_IDENTIFIER) {
        free_token(&fn_ident);
        return 1;
    }
    char *name = strdup(fn_ident.value);
    free_token(&fn_ident);
    if (name == NULL) {
        return 1;
    }

    Token open_paren;
    if (next_token(self, &open_paren) != 0) {
        free(name);
        return 1;
    }
    if (open_paren.type != T_LEFT_PAREN) {
        free_token(&open_paren);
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
        if (next_token(self, &colon) != 0) {
            free(arg_name);
            free_function_arguments(&args);
            free(name);
            return 1;
        }
        if (colon.type != T_COLON) {
            free_token(&colon);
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
        DataType data_type;
        int type_status = data_type_from_token(&type_token, &data_type);
        free_token(&type_token);
        if (type_status != 0) {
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
        }

        FunctionArgument arg;
        arg.name = arg_name;
        arg.data_type = data_type;
        if (function_arguments_push(&args, arg) != 0) {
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

    Ast body;
    if (parse_unknown(self, &body) != 0) {
        free_function_signature(&signature);
        return 1;
    }

    ast_part->tag = Function;
    ast_part->Function.signature = signature;
    ast_part->Function.body = body;
    return 0;
}

int parse_import(Parser *self, AstPart *ast_part) {
    Token import_token;
    if (next_token(self, &import_token) != 0) {
        return 1;
    }
    if (import_token.type != T_KEY_WORD || import_token.keyword != KW_import) {
        free_token(&import_token);
        return 1;
    }
    free_token(&import_token);

    Token identifier;
    if (next_token(self, &identifier) != 0) {
        return 1;
    }
    if (identifier.type != T_IDENTIFIER) {
        free_token(&identifier);
        return 1;
    }
    char *name = strdup(identifier.value);
    free_token(&identifier);
    if (name == NULL) {
        return 1;
    }

    int is_error = 0;
    Token next;
    if (next_token(self, &next) == 0) {
        if (next.type == T_EOF || next.type != T_DOT) {
            is_error = 1;
        } else {
            Token asterisk;
            if (next_token(self, &asterisk) == 0) {
                if (asterisk.type == T_EOF || asterisk.type != T_MULTIPLY) {
                    is_error = 1;
                }
                free_token(&asterisk);
            }
        }
        free_token(&next);
    }
    if (is_error) {
        free(name);
        return 1;
    }

    ast_part->tag = Import;
    ast_part->Import.name = name;
    return 0;
}
