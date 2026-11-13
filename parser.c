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
    if (hashtable_new(&self->hash_table) != 0) {
        free(ast_part);
        return 1;
    }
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

int operation_compare(Operation operation, Operation other) {
    switch (operation) {
    case Operation_Or:
        switch (other) {
        case Operation_Or:
            return 0;
        default:
            return 1;
        }
    case Operation_And:
        switch (other) {
        case Operation_Or:
            return -1;
        case Operation_And:
            return 0;
        default:
            return 1;
        }
    case Operation_Equal:
    case Operation_NotEqual:
        switch (other) {
        case Operation_Or:
        case Operation_And:
            return -1;
        case Operation_Equal:
        case Operation_NotEqual:
            return 0;
        default:
            return 1;
        }
    case Operation_Less:
    case Operation_LessEqual:
    case Operation_GreaterEqual:
    case Operation_Greater:
        switch (other) {
        case Operation_Or:
        case Operation_And:
        case Operation_Equal:
        case Operation_NotEqual:
            return -1;
        case Operation_Less:
        case Operation_LessEqual:
        case Operation_GreaterEqual:
        case Operation_Greater:
            return 0;
        default:
            return 1;
        }
    case Operation_Addition:
    case Operation_Subtraction:
        switch (other) {
        case Operation_Multiplication:
        case Operation_Division:
            return -1;
        case Operation_Addition:
        case Operation_Subtraction:
            return 0;
        default:
            return 1;
        }
    case Operation_Multiplication:
    case Operation_Division:
        switch (other) {
        case Operation_Multiplication:
        case Operation_Division:
            return 0;
        default:
            return 1;
        }
    }
    return 0;
}

int operation_from_token(const Token *token, Operation *operation) {
    switch (token->type) {
    case T_MULTIPLY:
        *operation = Operation_Multiplication;
        return 0;
    case T_DIVIDED:
        *operation = Operation_Division;
        return 0;
    case T_MINUS:
        *operation = Operation_Subtraction;
        return 0;
    case T_PLUS:
        *operation = Operation_Addition;
        return 0;
    case T_IS_EQUAL:
        *operation = Operation_Equal;
        return 0;
    case T_IS_NOT_EQUAL:
        *operation = Operation_NotEqual;
        return 0;
    case T_GREATER:
        *operation = Operation_Greater;
        return 0;
    case T_GREATER_EQUAL:
        *operation = Operation_GreaterEqual;
        return 0;
    case T_LESS:
        *operation = Operation_Less;
        return 0;
    case T_LESS_EQUAL:
        *operation = Operation_LessEqual;
        return 0;
    case T_OR:
        *operation = Operation_Or;
        return 0;
    case T_AND:
        *operation = Operation_And;
        return 0;
    default:
        return 1;
    }
}

short precedence_from_operation(Operation operation) {
    switch (operation) {
    case Operation_Multiplication:
    case Operation_Division:
        return 3;
    case Operation_Addition:
    case Operation_Subtraction:
        return 4;
    case Operation_Less:
    case Operation_LessEqual:
    case Operation_Greater:
    case Operation_GreaterEqual:
        return 6;
    case Operation_NotEqual:
    case Operation_Equal:
        return 7;
    case Operation_And:
        return 11;
    case Operation_Or:
        return 12;
    }
    return 0;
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
    case If:
        free_ast_part(ast_part->If.condition);
        free(ast_part->If.condition);
        free_ast_vec(&ast_part->If.body);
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
    case ArithmeticPart_String:
        free(arithmetic_part->String.value);
        break;
    case ArithmeticPart_Identifier:
        free(arithmetic_part->Identifier.name);
        free(arithmetic_part->Identifier.data_type);
        break;
    case ArithmeticPart_FunctionCall:
        free(arithmetic_part->FunctionCall.name);
        free_function_arguments(&arithmetic_part->FunctionCall.arguments);
        break;
    }
}

void free_data_type_with_value(DataTypeWithValue *data_type) {
    if (data_type->tag == DataTypeWithValue_String) {
        free(data_type->String.value);
    }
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
        if (arguments->items[i].data_type != NULL) {
            free_function_argument_data_type(arguments->items[i].data_type);
        }
    }
    free(arguments->items);
}

int copy_arithmetic_part(ArithmeticPart *arithmetic_part,
                         ArithmeticPart *copy) {
    copy->tag = arithmetic_part->tag;
    switch (arithmetic_part->tag) {
    case ArithmeticPart_Operation:
        copy->Operation.operation = arithmetic_part->Operation.operation;
        copy->Operation.left_side = malloc(sizeof(ArithmeticPart));
        if (copy->Operation.left_side == NULL) {
            return 1;
        }
        if (copy_arithmetic_part(arithmetic_part->Operation.left_side,
                                 copy->Operation.left_side) != 0) {
            free(copy->Operation.left_side);
            return 1;
        }
        copy->Operation.right_side = malloc(sizeof(ArithmeticPart));
        if (copy->Operation.right_side == NULL) {
            free_arithmetic_part(copy->Operation.left_side);
            free(copy->Operation.left_side);
            return 1;
        }
        if (copy_arithmetic_part(arithmetic_part->Operation.right_side,
                                 copy->Operation.right_side) != 0) {
            free(copy->Operation.right_side);
            free_arithmetic_part(copy->Operation.left_side);
            free(copy->Operation.left_side);
            return 1;
        }
        return 0;
    case ArithmeticPart_Int:
        copy->Int.value = arithmetic_part->Int.value;
        return 0;
    case ArithmeticPart_Double:
        copy->Double.value = arithmetic_part->Double.value;
        return 0;
    case ArithmeticPart_String:
        copy->String.value = strdup(arithmetic_part->String.value);
        if (copy->String.value == NULL) {
            return 1;
        }
        return 0;
    case ArithmeticPart_Identifier:
        copy->Identifier.name = strdup(arithmetic_part->Identifier.name);
        if (copy->Identifier.name == NULL) {
            return 1;
        }
        copy->Identifier.data_type = NULL;
        if (arithmetic_part->Identifier.data_type != NULL) {
            copy->Identifier.data_type = malloc(sizeof(DataType));
            if (copy->Identifier.data_type == NULL) {
                free(copy->Identifier.name);
                return 1;
            }
            *copy->Identifier.data_type =
                *arithmetic_part->Identifier.data_type;
        }
        return 0;
    case ArithmeticPart_FunctionCall:
        copy->FunctionCall.name = strdup(arithmetic_part->FunctionCall.name);
        if (copy->FunctionCall.name == NULL) {
            return 1;
        }
        if (copy_function_arguments(&arithmetic_part->FunctionCall.arguments,
                                    &copy->FunctionCall.arguments) != 0) {
            free(copy->FunctionCall.name);
            return 1;
        }
        return 0;
    case ArithmeticPart_Unit:
        return 0;
    }
    return 0;
}

int create_function_argument_variable_value(
    VariableValue *variable_value,
    FunctionArgumentDataType **function_argument_data_type) {
    *function_argument_data_type = malloc(sizeof(FunctionArgumentDataType));
    if (*function_argument_data_type == NULL) {
        return 1;
    }
    (*function_argument_data_type)->tag =
        FunctionArgumentDataType_VariableValue;
    (*function_argument_data_type)->VariableValue = variable_value;
    return 0;
}

int create_function_argument_arithmetic_part(
    ArithmeticPart *arithmetic_part,
    FunctionArgumentDataType **function_argument_data_type) {
    *function_argument_data_type = malloc(sizeof(FunctionArgumentDataType));
    if (*function_argument_data_type == NULL) {
        return 1;
    }
    (*function_argument_data_type)->tag =
        FunctionArgumentDataType_ArithmeticPart;
    (*function_argument_data_type)->ArithmeticPart = arithmetic_part;
    return 0;
}

void free_function_argument_data_type(
    FunctionArgumentDataType *function_argument_data_type) {
    switch (function_argument_data_type->tag) {
    case FunctionArgumentDataType_VariableValue:
        free_variable_value(function_argument_data_type->VariableValue);
        break;
    case FunctionArgumentDataType_ArithmeticPart:
        free_arithmetic_part(function_argument_data_type->ArithmeticPart);
        free(function_argument_data_type->ArithmeticPart);
        break;
    }
    free(function_argument_data_type);
}

int copy_function_argument_data_type(
    FunctionArgumentDataType *function_argument_data_type,
    FunctionArgumentDataType **copy) {
    if (function_argument_data_type == NULL) {
        *copy = NULL;
        return 0;
    }
    switch (function_argument_data_type->tag) {
    case FunctionArgumentDataType_VariableValue: {
        VariableValue *variable_value;
        if (copy_variable_value(function_argument_data_type->VariableValue,
                                &variable_value) != 0) {
            return 1;
        }
        if (create_function_argument_variable_value(variable_value, copy) !=
            0) {
            free_variable_value(variable_value);
            return 1;
        }
        return 0;
    }
    case FunctionArgumentDataType_ArithmeticPart: {
        ArithmeticPart *arithmetic_part = malloc(sizeof(ArithmeticPart));
        if (arithmetic_part == NULL) {
            return 1;
        }
        if (copy_arithmetic_part(function_argument_data_type->ArithmeticPart,
                                 arithmetic_part) != 0) {
            free(arithmetic_part);
            return 1;
        }
        if (create_function_argument_arithmetic_part(arithmetic_part, copy) !=
            0) {
            free_arithmetic_part(arithmetic_part);
            free(arithmetic_part);
            return 1;
        }
        return 0;
    }
    }
    return 0;
}

int copy_function_argument(FunctionArgument *argument, FunctionArgument *copy) {
    copy->name = NULL;
    if (argument->name != NULL) {
        copy->name = strdup(argument->name);
        if (copy->name == NULL) {
            return 1;
        }
    }
    if (copy_function_argument_data_type(argument->data_type,
                                         &copy->data_type) != 0) {
        free(copy->name);
        return 1;
    }
    return 0;
}

int copy_function_arguments(FunctionArguments *arguments,
                            FunctionArguments *copy) {
    copy->items = NULL;
    copy->length = 0;
    copy->capacity = 0;
    for (int i = 0; i < arguments->length; i++) {
        FunctionArgument argument;
        if (copy_function_argument(&arguments->items[i], &argument) != 0) {
            free_function_arguments(copy);
            return 1;
        }
        if (function_arguments_push(copy, argument) != 0) {
            free(argument.name);
            if (argument.data_type != NULL) {
                free_function_argument_data_type(argument.data_type);
            }
            free_function_arguments(copy);
            return 1;
        }
    }
    return 0;
}

void free_function_signature(FunctionSignature *signature) {
    free(signature->name);
    free_function_arguments(&signature->args);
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
        arithmetic_part->tag = ArithmeticPart_Identifier;
        arithmetic_part->Identifier.name = name;
        arithmetic_part->Identifier.data_type = NULL;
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

int hashtable_entry_from_function_signature(FunctionSignature *signature,
                                            HashtableEntry **entry) {
    *entry = malloc(sizeof(HashtableEntry));
    if (*entry == NULL) {
        return 1;
    }
    (*entry)->tag = HashtableEntry_FunctionSignature;
    (*entry)->FunctionSignature.name = strdup(signature->name);
    if ((*entry)->FunctionSignature.name == NULL) {
        free(*entry);
        *entry = NULL;
        return 1;
    }
    if (copy_function_arguments(&signature->args,
                                &(*entry)->FunctionSignature.arguments) != 0) {
        free((*entry)->FunctionSignature.name);
        free(*entry);
        *entry = NULL;
        return 1;
    }
    (*entry)->FunctionSignature.return_type = signature->return_type;
    (*entry)->FunctionSignature.indent = signature->indent;
    return 0;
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
        case KW_val: {
            Token name_token;
            if (expect_token(self, T_IDENTIFIER, &name_token) != 0) {
                return 1;
            }
            int mutability = 0;
            int status =
                parse_statement(self, name_token.value, &mutability, ast_part);
            free_token(&name_token);
            if (status != 0) {
                return 1;
            }
            return 0;
        }
        case KW_var: {
            Token name_token;
            if (expect_token(self, T_IDENTIFIER, &name_token) != 0) {
                return 1;
            }
            int mutability = 1;
            int status =
                parse_statement(self, name_token.value, &mutability, ast_part);
            free_token(&name_token);
            if (status != 0) {
                return 1;
            }
            return 0;
        }
        case KW_while:
            if (parse_while(self, ast_part) != 0) {
                return 1;
            }
            return 0;
        case KW_if:
            if (parse_if(self, ast_part) != 0) {
                return 1;
            }
            return 0;
        case KW_return:
            fprintf(stderr, "TODO: return\n");
            return 1;
        default:
            return 1;
        }
    case T_DOUBLE:
        ast_part->tag = Double;
        ast_part->Double.value = strtof(next->value, NULL);
        return 0;
    case T_IDENTIFIER: {
        int status = parse_statement(self, next->value, NULL, ast_part);
        if (status != 0) {
            return 1;
        }
        return 0;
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
        ast_part->tag = String;
        ast_part->String.value = strdup(next->value);
        if (ast_part->String.value == NULL) {
            return 1;
        }
        return 0;
    case T_LEFT_PAREN: {
        Token *peeked;
        if (peek_token(self, &peeked) == 0 && peeked->type == T_RIGHT_PAREN) {
            Token close_paren;
            next_token(self, &close_paren);
            free_token(&close_paren);
            ast_part->tag = Unit;
            return 0;
        }
        fprintf(stderr, "TODO: parentheses\n");
        return 1;
    }
    case T_RIGHT_PAREN:
    case T_MINUS:
    case T_PLUS:
        fprintf(stderr, "TODO: operators at the start of a statement\n");
        return 1;
    case T_AT: {
        self->main_found += 1;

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
