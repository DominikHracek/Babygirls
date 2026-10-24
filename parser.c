// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

#include "debug.h"
#include "hashtable.h"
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
    self->indent = 0;
    self->hash_table = hashtable_new();
    return 0;
}

void free_parser(Parser *self) {
    free_ast_vec(&self->ast);
    hashtable_free(&self->hash_table);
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

int ast_vec_push(Ast *ast, AstPart ast_part) {
    if (ast->length >= ast->capacity) {
        int new_capacity = ast->capacity == 0 ? 8 : ast->capacity * 2;
        AstPart *new_parts =
            realloc(ast->parts, new_capacity * sizeof(AstPart));
        if (new_parts == NULL) {
            return 1;
        }
        ast->parts = new_parts;
        ast->capacity = new_capacity;
    }
    ast->parts[ast->length] = ast_part;
    ast->length += 1;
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

int token_to_string(const Token *token, char **string) {
    const char *text = NULL;
    char number[32];
    switch (token->type) {
    case T_KEY_WORD:
        switch (token->keyword) {
        case KW_def:
            text = "def";
            break;
        case KW_do:
            text = "do";
            break;
        case KW_Double:
            text = "double";
            break;
        case KW_else:
            text = "else";
            break;
        case KW_if:
            text = "if";
            break;
        case KW_import:
            text = "import";
            break;
        case KW_Int:
            text = "int";
            break;
        case KW_return:
            text = "return";
            break;
        case KW_String:
            text = "string";
            break;
        case KW_then:
            text = "then";
            break;
        case KW_Unit:
            text = "unit";
            break;
        case KW_val:
            text = "val";
            break;
        case KW_var:
            text = "var";
            break;
        case KW_while:
            text = "while";
            break;
        default:
            return 1;
        }
        break;
    case T_IDENTIFIER:
    case T_DOUBLE:
    case T_STRING:
        text = token->value;
        break;
    case T_INTEGER:
        snprintf(number, sizeof(number), "%ld", strtol(token->value, NULL, 10));
        text = number;
        break;
    case T_LEFT_PAREN:
        text = "openParen";
        break;
    case T_RIGHT_PAREN:
        text = "closeParen";
        break;
    case T_DOT:
        text = "dot";
        break;
    case T_MULTIPLY:
        text = "asterisk";
        break;
    case T_COLON:
        text = "colon";
        break;
    case T_SEMICOLON:
        text = "semicolon";
        break;
    case T_COMMA:
        text = "comma";
        break;
    case T_MINUS:
        text = "minus";
        break;
    case T_PLUS:
        text = "plus";
        break;
    case T_EQUALS:
        text = "equal";
        break;
    case T_GREATER:
        text = "greaterThan";
        break;
    case T_LESS:
        text = "lessThan";
        break;
    case T_AT:
        text = "main";
        break;
    default:
        return 1;
    }
    if (text == NULL) {
        return 1;
    }
    *string = strdup(text);
    if (*string == NULL) {
        return 1;
    }
    return 0;
}

int token_equals(const Token *left, const Token *right) {
    if (left->type != right->type) {
        return 0;
    }
    switch (left->type) {
    case T_KEY_WORD:
        return left->keyword == right->keyword;
    case T_IDENTIFIER:
    case T_STRING:
        return strcmp(left->value, right->value) == 0;
    case T_INTEGER:
        return strtol(left->value, NULL, 10) == strtol(right->value, NULL, 10);
    case T_DOUBLE:
        return strtof(left->value, NULL) == strtof(right->value, NULL);
    default:
        return 1;
    }
}

int data_type_from_token(const Token *token, DataType *data_type) {
    if (token->type != T_KEY_WORD) {
        return 1;
    }
    switch (token->keyword) {
    case KW_Unit:
        *data_type = DataType_Unit;
        return 0;
    case KW_Int:
        *data_type = DataType_Int;
        return 0;
    case KW_Double:
        *data_type = DataType_Double;
        return 0;
    case KW_String:
        *data_type = DataType_String;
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
    case Variable:
        free(ast_part->Variable.name);
        if (ast_part->Variable.data_type != NULL) {
            free_variable_value(ast_part->Variable.data_type);
        }
        break;
    }
}

void free_data_type_with_value(DataTypeWithValue *data_type) {
    if (data_type->tag == DataTypeWithValue_String) {
        free(data_type->String.value);
    }
}

int create_known_variable_value(DataTypeWithValue data_type,
                                VariableValue **variable_value) {
    *variable_value = malloc(sizeof(VariableValue));
    if (*variable_value == NULL) {
        return 1;
    }
    (*variable_value)->tag = Known;
    (*variable_value)->Known = data_type;
    return 0;
}

int create_unknown_variable_value(DataType *data_type,
                                  VariableValue **variable_value) {
    if (data_type == NULL) {
        *variable_value = NULL;
        return 0;
    }
    *variable_value = malloc(sizeof(VariableValue));
    if (*variable_value == NULL) {
        return 1;
    }
    (*variable_value)->tag = Unknown;
    (*variable_value)->Unknown = *data_type;
    return 0;
}

void free_variable_value(VariableValue *variable_value) {
    if (variable_value->tag == Known) {
        free_data_type_with_value(&variable_value->Known);
    }
    free(variable_value);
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

int expect_token(Parser *self, tType type, Token *token) {
    if (next_token(self, token) != 0) {
        return 1;
    }
    if (token->type != type) {
        free_token(token);
        return 1;
    }
    return 0;
}

int expect_keyword(Parser *self, tKeyword keyword, Token *token) {
    if (next_token(self, token) != 0) {
        return 1;
    }
    if (token->type != T_KEY_WORD || token->keyword != keyword) {
        free_token(token);
        return 1;
    }
    return 0;
}

DataType data_type_from_data_type_with_value(const DataTypeWithValue *value) {
    switch (value->tag) {
    case DataTypeWithValue_Int:
        return DataType_Int;
    case DataTypeWithValue_String:
        return DataType_String;
    case DataTypeWithValue_Double:
        return DataType_Double;
    case DataTypeWithValue_Unit:
        return DataType_Unit;
    }
    return DataType_Unit;
}

int data_type_with_value_from_token(Parser *self, const Token *token,
                                    DataTypeWithValue *data_type) {
    switch (token->type) {
    case T_DOUBLE:
        data_type->tag = DataTypeWithValue_Double;
        data_type->Double.value = strtof(token->value, NULL);
        return 0;
    case T_INTEGER:
        data_type->tag = DataTypeWithValue_Int;
        data_type->Int.value = (int)strtol(token->value, NULL, 10);
        return 0;
    case T_STRING:
        data_type->tag = DataTypeWithValue_String;
        data_type->String.value = strdup(token->value);
        if (data_type->String.value == NULL) {
            return 1;
        }
        return 0;
    case T_LEFT_PAREN: {
        Token close_paren;
        if (expect_token(self, T_RIGHT_PAREN, &close_paren) != 0) {
            return 1;
        }
        free_token(&close_paren);
        data_type->tag = DataTypeWithValue_Unit;
        return 0;
    }
    default:
        return 1;
    }
}

int parse(Parser *self) {
    AstPart import;
    if (parse_import(self, &import) != 0) {
        return 1;
    }
    if (ast_push(self, import) != 0) {
        free_ast_part(&import);
        return 1;
    }
    while (1) {
        Token next;
        if (next_token(self, &next) != 0) {
            return 1;
        }
        if (next.type == T_EOF) {
            free_token(&next);
            break;
        }

        AstPart ast_part;
        int status = parse_unknown(self, &next, &ast_part);
        free_token(&next);
        if (status == 2) {
            continue;
        }
        if (status != 0) {
            return 1;
        }
        if (ast_push(self, ast_part) != 0) {
            free_ast_part(&ast_part);
            return 1;
        }
    }
    return 0;
}

int parse_unknown(Parser *self, Token *next, AstPart *ast_part) {
    switch (next->type) {
    case T_LF:
        return 2;
    case T_INDENT:
        self->indent += 1;
        return 2;
    case T_DEDENT:
        self->indent -= 1;
        return 2;
    case T_KEY_WORD:
        switch (next->keyword) {
        case KW_def:
            if (parse_function(self, ast_part) != 0) {
                return 1;
            }
            return 0;
        case KW_import:
            if (parse_import(self, ast_part) != 0) {
                return 1;
            }
            return 0;
        case KW_val:
            if (parse_variable(self, 0, ast_part) != 0) {
                return 1;
            }
            return 0;
        case KW_var:
            if (parse_variable(self, 1, ast_part) != 0) {
                return 1;
            }
            return 0;
        case KW_Double:
        case KW_if:
        case KW_return:
        case KW_Unit:
        case KW_while:
            fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__, __LINE__);
            abort();
        default:
            return 1;
        }
    case T_DOUBLE:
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
        return 1;
    }
}

int parse_function(Parser *self, AstPart *ast_part) {
    short start_indent = self->indent;
    Token fn_ident;
    if (expect_token(self, T_IDENTIFIER, &fn_ident) != 0) {
        return 1;
    }
    char *name = strdup(fn_ident.value);
    free_token(&fn_ident);
    if (name == NULL) {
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

    Token equal;
    if (expect_token(self, T_EQUALS, &equal) != 0) {
        free_function_arguments(&args);
        free(name);
        free(return_type);
        return 1;
    }
    free_token(&equal);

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
    DBG(&signature);

    Ast body = {.parts = NULL, .length = 0, .capacity = 0};
    while (start_indent > self->indent) {
        Token body_token;
        if (next_token(self, &body_token) != 0) {
            free_ast_vec(&body);
            free_function_signature(&signature);
            return 1;
        }
        if (body_token.type == T_EOF) {
            free_token(&body_token);
            free_ast_vec(&body);
            free_function_signature(&signature);
            return 1;
        }
        AstPart function_body;
        int body_status = parse_unknown(self, &body_token, &function_body);
        free_token(&body_token);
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

int parse_import(Parser *self, AstPart *ast_part) {
    Token import_token;
    if (expect_keyword(self, KW_import, &import_token) != 0) {
        return 1;
    }
    free_token(&import_token);

    Token identifier;
    if (expect_token(self, T_IDENTIFIER, &identifier) != 0) {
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

int parse_variable(Parser *self, int mutable, AstPart *ast_part) {
    // TODO: need to insert the var into the hash table
    Token identifier;
    if (expect_token(self, T_IDENTIFIER, &identifier) != 0) {
        return 1;
    }
    char *name = strdup(identifier.value);
    free_token(&identifier);
    if (name == NULL) {
        return 1;
    }

    DataType declared_type;
    DataType *left_data_type = NULL;
    Token *peeked;
    if (peek_token(self, &peeked) == 0 && peeked->type == T_COLON) {
        Token colon;
        next_token(self, &colon);
        free_token(&colon);

        Token type_token;
        if (next_token(self, &type_token) != 0) {
            free(name);
            return 1;
        }
        int type_status = data_type_from_token(&type_token, &declared_type);
        free_token(&type_token);
        if (type_status != 0) {
            free(name);
            return 1;
        }
        left_data_type = &declared_type;
    }

    Token equal;
    if (expect_token(self, T_EQUALS, &equal) != 0) {
        free(name);
        return 1;
    }
    free_token(&equal);

    Token variable;
    if (next_token(self, &variable) != 0) {
        free(name);
        return 1;
    }
    if (variable.type == T_EOF) {
        free_token(&variable);
        free(name);
        return 1;
    }

    VariableValue *binding_data_type = NULL;
    if (variable.type == T_IDENTIFIER) {
        char *right_name = strdup(variable.value);
        free_token(&variable);
        if (right_name == NULL) {
            free(name);
            return 1;
        }

        DataType right_declared_type;
        DataType *right_data_type = NULL;
        Token *right_peeked;
        if (peek_token(self, &right_peeked) == 0 &&
            right_peeked->type == T_COLON) {
            Token colon;
            next_token(self, &colon);
            free_token(&colon);

            Token type_token;
            if (next_token(self, &type_token) != 0) {
                free(right_name);
                free(name);
                return 1;
            }
            int type_status =
                data_type_from_token(&type_token, &right_declared_type);
            free_token(&type_token);
            if (type_status != 0) {
                free(right_name);
                free(name);
                return 1;
            }
            right_data_type = &right_declared_type;
        }

        int status = 0;
        if (right_data_type != NULL) {
            short *shadow_indent =
                hashtable_get_indent(&self->hash_table, right_name);
            if (shadow_indent != NULL) {
                if (*shadow_indent < self->indent) {
                    if (left_data_type != NULL) {
                        if (*left_data_type != *right_data_type) {
                            status = 1;
                        } else {
                            status = create_unknown_variable_value(
                                left_data_type, &binding_data_type);
                        }
                    } else {
                        status = create_unknown_variable_value(
                            right_data_type, &binding_data_type);
                        if (status == 0) {
                            status = hashtable_insert(&self->hash_table,
                                                      right_name, self->indent);
                            if (status != 0) {
                                free_variable_value(binding_data_type);
                                binding_data_type = NULL;
                            }
                        }
                    }
                } else {
                    status = 1;
                }
            } else {
                status = create_unknown_variable_value(left_data_type,
                                                       &binding_data_type);
            }
        } else {
            status = create_unknown_variable_value(left_data_type,
                                                   &binding_data_type);
        }
        free(right_name);
        if (status != 0) {
            free(name);
            return 1;
        }
    } else {
        DataTypeWithValue known_data_type;
        int known_status =
            data_type_with_value_from_token(self, &variable, &known_data_type);
        free_token(&variable);
        if (known_status != 0) {
            free(name);
            return 1;
        }
        if (create_known_variable_value(known_data_type, &binding_data_type) !=
            0) {
            free_data_type_with_value(&known_data_type);
            free(name);
            return 1;
        }
    }

    ast_part->tag = Variable;
    ast_part->Variable.mut = mutable;
    ast_part->Variable.name = name;
    ast_part->Variable.data_type = binding_data_type;
    ast_part->Variable.indent = self->indent;
    return 0;
}
