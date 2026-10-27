// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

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
    self->main_found = 0;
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
        text = "(";
        break;
    case T_RIGHT_PAREN:
        text = ")";
        break;
    case T_DOT:
        text = ".";
        break;
    case T_MULTIPLY:
        text = "*";
        break;
    case T_DIVIDED:
        text = "/";
        break;
    case T_COLON:
        text = ":";
        break;
    case T_SEMICOLON:
        text = ";";
        break;
    case T_COMMA:
        text = ",";
        break;
    case T_MINUS:
        text = "-";
        break;
    case T_PLUS:
        text = "+";
        break;
    case T_EQUALS:
        text = "=";
        break;
    case T_GREATER:
        text = ">";
        break;
    case T_GREATER_EQUAL:
        text = ">=";
        break;
    case T_LESS:
        text = "<";
        break;
    case T_LESS_EQUAL:
        text = "<=";
        break;
    case T_AT:
        text = "main";
        break;
    case T_LF:
        text = "\n";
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
    case Greater:
    case Int:
    case Double:
    case Less:
    case GreaterEqual:
    case LessEqual:
    case Unit:
        break;
    case String:
        free(ast_part->String.value);
        break;
    case While:
        free_ast_part(ast_part->While.condition);
        free(ast_part->While.condition);
        free_ast_vec(&ast_part->While.body);
        break;
    case Statement:
        if (ast_part->Statement.left_side != NULL) {
            free_hashtable_entry(ast_part->Statement.left_side);
        }
        free_arithmetic_part(&ast_part->Statement.right_side);
        break;
    case Arithmetic:
        free_arithmetic_part(&ast_part->Arithmetic);
        break;
    }
}

void free_arithmetic_part(ArithmeticPart *arithmetic_part) {
    switch (arithmetic_part->tag) {
    case ArithmeticPart_Operation:
        free_arithmetic_part(arithmetic_part->Operation.left_side);
        free(arithmetic_part->Operation.left_side);
        free_arithmetic_part(arithmetic_part->Operation.right_side);
        free(arithmetic_part->Operation.right_side);
        break;
    case ArithmeticPart_Int:
    case ArithmeticPart_Double:
    case ArithmeticPart_Unit:
        break;
    case ArithmeticPart_Identifier:
        free(arithmetic_part->Identifier.name);
        free(arithmetic_part->Identifier.data_type);
        break;
    case ArithmeticPart_Function:
        free_function_signature(&arithmetic_part->Function.signature);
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

int copy_data_type(DataType *data_type, DataType **copy) {
    if (data_type == NULL) {
        *copy = NULL;
        return 0;
    }
    *copy = malloc(sizeof(DataType));
    if (*copy == NULL) {
        return 1;
    }
    **copy = *data_type;
    return 0;
}

int copy_data_type_with_value(DataTypeWithValue *value,
                              DataTypeWithValue *copy) {
    *copy = *value;
    if (value->tag == DataTypeWithValue_String) {
        copy->String.value = strdup(value->String.value);
        if (copy->String.value == NULL) {
            return 1;
        }
    }
    return 0;
}

int copy_variable_value(VariableValue *value, VariableValue **copy) {
    if (value == NULL) {
        *copy = NULL;
        return 0;
    }
    *copy = malloc(sizeof(VariableValue));
    if (*copy == NULL) {
        return 1;
    }
    (*copy)->tag = value->tag;
    if (value->tag == Known) {
        if (copy_data_type_with_value(&value->Known, &(*copy)->Known) != 0) {
            free(*copy);
            *copy = NULL;
            return 1;
        }
    } else {
        (*copy)->Unknown = value->Unknown;
    }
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

int expect_indent(Parser *self) {
    Token *peeked;
    while (1) {
        if (peek_token(self, &peeked) != 0) {
            return 1;
        }
        if (peeked->type == T_INDENT) {
            Token indent_token;
            next_token(self, &indent_token);
            free_token(&indent_token);
            self->indent += 1;
        } else if (peeked->type == T_DEDENT) {
            Token indent_token;
            next_token(self, &indent_token);
            free_token(&indent_token);
            self->indent -= 1;
        } else {
            break;
        }
    }
    if (peeked->type == T_EOF) {
        return 1;
    }
    return 0;
}

int read_data_type(Parser *self, DataType **data_type) {
    *data_type = NULL;
    Token *peeked;
    if (peek_token(self, &peeked) != 0 || peeked->type != T_COLON) {
        return 0;
    }
    Token colon;
    next_token(self, &colon);
    free_token(&colon);

    Token type_token;
    if (next_token(self, &type_token) != 0) {
        return 1;
    }
    DataType declared_type;
    int type_status = data_type_from_token(&type_token, &declared_type);
    free_token(&type_token);
    if (type_status != 0) {
        return 1;
    }
    *data_type = malloc(sizeof(DataType));
    if (*data_type == NULL) {
        return 1;
    }
    **data_type = declared_type;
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

int arithmetic_part_from_token(Parser *self, Token *token,
                               ArithmeticPart *arithmetic_part) {
    switch (token->type) {
    case T_DOUBLE:
        arithmetic_part->tag = ArithmeticPart_Double;
        arithmetic_part->Double.value = strtof(token->value, NULL);
        return 0;
    case T_IDENTIFIER: {
        char *name = strdup(token->value);
        if (name == NULL) {
            return 1;
        }
        DataType *data_type;
        if (read_data_type(self, &data_type) != 0) {
            free(name);
            return 1;
        }
        arithmetic_part->tag = ArithmeticPart_Identifier;
        arithmetic_part->Identifier.name = name;
        arithmetic_part->Identifier.data_type = data_type;
        return 0;
    }
    case T_INTEGER:
        arithmetic_part->tag = ArithmeticPart_Int;
        arithmetic_part->Int.value = (int)strtol(token->value, NULL, 10);
        return 0;
    default:
        return 1;
    }
}

void ast_part_from_hashtable_entry(HashtableEntry *entry, AstPart *ast_part) {
    ast_part->tag = Variable;
    ast_part->Variable.mut = entry->mut;
    ast_part->Variable.name = entry->name;
    ast_part->Variable.data_type = entry->data_type;
    ast_part->Variable.indent = entry->indent;
    free(entry);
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
            if (parse_function(self, 0, ast_part) != 0) {
                return 1;
            }
            return 0;
        // NOTE: this should be probably removed as there can only be a single
        // import statement at the top of the file given the project description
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
        case KW_while:
            if (parse_while(self, ast_part) != 0) {
                return 1;
            }
            return 0;
        case KW_Double:
        case KW_if:
        case KW_return:
            fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__, __LINE__);
            abort();
        default:
            return 1;
        }
    case T_DOUBLE:
        ast_part->tag = Double;
        ast_part->Double.value = strtof(next->value, NULL);
        return 0;
    case T_IDENTIFIER: {
        DataType *data_type;
        if (read_data_type(self, &data_type) != 0) {
            return 1;
        }
        Token *peeked;
        if (peek_token(self, &peeked) == 0 && peeked->type == T_EQUALS) {
            Token equal;
            next_token(self, &equal);
            free_token(&equal);
            ArithmeticPart identifier;
            if (parse_statement(self, next, data_type, &identifier) != 0) {
                free(data_type);
                return 1;
            }

            // although this is semantic analysis' job, I'm checking for
            // validity of the variable name regardless, cuz why not :)
            long hashed_index;
            HashtableEntry *hashed_entry =
                hashtable_get(&self->hash_table, next->value, &hashed_index);
            if (hashed_entry == NULL) {
                free_arithmetic_part(&identifier);
                free(data_type);
                return 1;
            }
            HashtableEntry *left_side;
            if (clone_hashtable_entry(hashed_entry, &left_side) != 0) {
                free_arithmetic_part(&identifier);
                free(data_type);
                return 1;
            }
            free(data_type);
            ast_part->tag = Statement;
            ast_part->Statement.left_side = left_side;
            ast_part->Statement.right_side = identifier;
            return 0;
        } else if (peek_token(self, &peeked) == 0 && peeked->type == T_LF) {
            char *name = strdup(next->value);
            if (name == NULL) {
                free(data_type);
                return 1;
            }
            // INFO: return type of a function, maybe change to an actual
            // ReturnType AstPart enum variant?
            ast_part->tag = Statement;
            ast_part->Statement.left_side = NULL;
            ast_part->Statement.right_side.tag = ArithmeticPart_Identifier;
            ast_part->Statement.right_side.Identifier.name = name;
            ast_part->Statement.right_side.Identifier.data_type = data_type;
            return 0;
        } else {
            free(data_type);
            // TODO: also possible that it's just a simple inline function like
            //  def fn(x: Int, y: Int) -> Int {
            //      x + y
            //  }
            //  or even just
            //  def fn(x: Int) -> Int {
            //      x
            //  }
            // BUG: this is most probably incorrect as this is not a function
            // definition, but a function call, and will therefore most
            // probably fail
            if (parse_function(self, 0, ast_part) != 0) {
                return 1;
            }
            return 0;
        }
    }
    case T_INTEGER:
        ast_part->tag = Int;
        ast_part->Int.value = (int)strtol(next->value, NULL, 10);
        return 0;
    case T_GREATER:
        ast_part->tag = Greater;
        return 0;
    case T_GREATER_EQUAL:
        ast_part->tag = GreaterEqual;
        return 0;
    case T_LESS:
        ast_part->tag = Less;
        return 0;
    case T_LESS_EQUAL:
        ast_part->tag = LessEqual;
        return 0;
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
        fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__, __LINE__);
        abort();
    case T_AT: {
        if (self->main_found) {
            return 1;
        }
        Token main_identifier;
        if (expect_token(self, T_IDENTIFIER, &main_identifier) != 0) {
            return 1;
        }
        int is_main = strcmp(main_identifier.value, "main") == 0;
        free_token(&main_identifier);
        if (!is_main) {
            return 1;
        }
        Token def_token;
        if (expect_keyword(self, KW_def, &def_token) != 0) {
            return 1;
        }
        free_token(&def_token);
        if (parse_function(self, 1, ast_part) != 0) {
            return 1;
        }
        return 0;
    }
    default:
        return 1;
    }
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
