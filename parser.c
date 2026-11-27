// strdup pro praci s clang misto gcc
#include "semantic.h"
#define _POSIX_C_SOURCE 200809L

/**
 * @file parser.c
 * @author Dominik Hráček <xhraced00>
 * @brief Jádro parseru: hlavní smyčka a pomocné funkce.
 */

#include "errors.h"
#include "parser.h"
#include "scanner.h"
#include "symtable.h"
#include <stdlib.h>
#include <string.h>

int init_parser(Parser *self) {
    int status;
    AstPart *ast_part = malloc(sizeof(AstPart) * 8);
    if (ast_part == NULL) {
        return INTERNAL_ERROR;
    }
    self->ast.length = 0;
    self->ast.capacity = 8;
    self->ast.parts = ast_part;
    self->has_peeked = 0;
    self->indent = 0;
    self->main_found = 0;
    status = symtable_new(&self->symtable);
    if (status != 0) {
        free(ast_part);
        return status;
    }
    return 0;
}

void free_parser(Parser *self) {
    free_ast_vec(&self->ast);
    symtable_free(self->symtable);
    if (self->has_peeked && self->peeked_status == 0) {
        free_token(&self->peeked);
    }
}

int ast_push(Parser *self, AstPart astpart) {
    // Zkontroluje, zda je dostatek místa pro přidání
    if (self->ast.length >= self->ast.capacity) {
        // Pokud ne, rozšíří kapacitu reallocem na dvojnásobnou velikost
        int new_capacity = self->ast.capacity * 2;
        AstPart *new_parser =
            realloc(self->ast.parts, new_capacity * sizeof(AstPart));
        if (new_parser == NULL) {
            return INTERNAL_ERROR;
        }
        // Pak aktualizuje pointer na části tak, aby ukazoval na novou
        // realokovanou paměť
        self->ast.parts = new_parser;
        self->ast.capacity = new_capacity;
    }
    // Přidá nový astpart na konec AST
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
            return INTERNAL_ERROR;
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
        return LEXICAL_ANALYSIS_ERROR;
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
            return SYNTACTIC_ANALYSIS_ERROR;
        }
    case Operation_And:
        switch (other) {
        case Operation_Or:
            return -1;
        case Operation_And:
            return 0;
        default:
            return SYNTACTIC_ANALYSIS_ERROR;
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
            return SYNTACTIC_ANALYSIS_ERROR;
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
            return SYNTACTIC_ANALYSIS_ERROR;
        }
    case Operation_Addition:
    case Operation_Subtraction:
        switch (other) {
        case Operation_Multiplication:
        case Operation_Division:
            return SYNTACTIC_ANALYSIS_ERROR;
        case Operation_Addition:
        case Operation_Subtraction:
            return 0;
        default:
            return -1;
        }
    case Operation_Multiplication:
    case Operation_Division:
        switch (other) {
        case Operation_Multiplication:
        case Operation_Division:
            return 0;
        default:
            return -1;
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
        return SYNTACTIC_ANALYSIS_ERROR;
    }
}

int clone_token(const Token *token, Token **clone) {
    *clone = malloc(sizeof(Token));
    if (*clone == NULL) {
        return 1;
    }
    **clone = *token;
    (*clone)->value = malloc(token->capacity * sizeof(char));
    if ((*clone)->value == NULL) {
        free(*clone);
        *clone = NULL;
        return 1;
    }
    memcpy((*clone)->value, token->value, token->length + 1);
    return 0;
}

int data_type_from_token(const Token *token, DataType *data_type) {
    if (token->type != T_KEY_WORD) {
        return SYNTACTIC_ANALYSIS_ERROR;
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
    case KW_Boolean:
        *data_type = DataType_Boolean;
        return 0;
    default:
        return SYNTACTIC_ANALYSIS_ERROR;
    }
}

int function_signature_arguments_push(FunctionSignatureArguments *self,
                                      FunctionSignatureArgument argument) {
    if (self->length >= self->capacity) {
        int new_capacity = self->capacity == 0 ? 8 : self->capacity * 2;
        FunctionSignatureArgument *new_items = realloc(
            self->items, new_capacity * sizeof(FunctionSignatureArgument));
        if (new_items == NULL) {
            return INTERNAL_ERROR;
        }
        self->items = new_items;
        self->capacity = new_capacity;
    }
    self->items[self->length] = argument;
    self->length += 1;
    return 0;
}

int function_call_arguments_push(FunctionCallArguments *self,
                                 FunctionCallArgument argument) {
    if (self->length >= self->capacity) {
        int new_capacity = self->capacity == 0 ? 8 : self->capacity * 2;
        FunctionCallArgument *new_items =
            realloc(self->items, new_capacity * sizeof(FunctionCallArgument));
        if (new_items == NULL) {
            return INTERNAL_ERROR;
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
    case If:
        free_if(&ast_part->If);
        break;
    case While:
        free_ast_part(ast_part->While.condition);
        free(ast_part->While.condition);
        free_ast_vec(&ast_part->While.body);
        break;
    case Statement:
        if (ast_part->Statement.left_side != NULL) {
            free_statement_left_side(ast_part->Statement.left_side);
        }
        free_arithmetic_part(&ast_part->Statement.right_side);
        break;
    case Arithmetic:
        free_arithmetic_part(&ast_part->Arithmetic);
        break;
    case Return:
        free_arithmetic_part(&ast_part->Return.expression);
        break;
    }
}

void free_if(IfStatement *if_statement) {
    free_ast_part(if_statement->condition);
    free(if_statement->condition);
    free_ast_vec(&if_statement->body);
    if (if_statement->else_statement != NULL) {
        free_else(if_statement->else_statement);
    }
}

void free_else(Else *else_statement) {
    switch (else_statement->tag) {
    case Else_Else_Statement:
        free_ast_vec(&else_statement->Else_Statement.body);
        break;
    case Else_ElseIf:
        free_if(else_statement->ElseIf);
        free(else_statement->ElseIf);
        break;
    }
    free(else_statement);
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
    case ArithmeticPart_Boolean:
    case ArithmeticPart_Unit:
        break;
    case ArithmeticPart_String:
        free(arithmetic_part->String.value);
        break;
    case ArithmeticPart_Not:
        free_arithmetic_part(arithmetic_part->Not.operand);
        free(arithmetic_part->Not.operand);
        break;
    case ArithmeticPart_Identifier:
        free(arithmetic_part->Identifier.name);
        break;
    case ArithmeticPart_FunctionCall:
        free(arithmetic_part->FunctionCall.name);
        free_function_call_arguments(&arithmetic_part->FunctionCall.arguments);
        break;
    }
}

void free_data_type_with_value(DataTypeWithValue *data_type) {
    if (data_type->tag == DataTypeWithValue_String) {
        free(data_type->String.value);
    }
}

int create_unknown_variable_data_type(DataType *data_type,
                                      VariableDataType **variable_data_type) {
    if (data_type == NULL) {
        *variable_data_type = NULL;
        return 0;
    }
    *variable_data_type = malloc(sizeof(VariableDataType));
    if (*variable_data_type == NULL) {
        return INTERNAL_ERROR;
    }
    (*variable_data_type)->tag = Unknown;
    (*variable_data_type)->Unknown = *data_type;
    return 0;
}

void free_variable_data_type(VariableDataType *variable_data_type) {
    if (variable_data_type->tag == Known) {
        free_data_type_with_value(&variable_data_type->Known);
    }
    free(variable_data_type);
}

void free_function_signature_arguments(FunctionSignatureArguments *arguments) {
    for (int i = 0; i < arguments->length; i++) {
        free(arguments->items[i].name);
        free(arguments->items[i].data_type);
    }
    free(arguments->items);
}

void free_function_call_arguments(FunctionCallArguments *arguments) {
    for (int i = 0; i < arguments->length; i++) {
        free(arguments->items[i].name);
        if (arguments->items[i].data_type != NULL) {
            free_arithmetic_part(arguments->items[i].data_type);
            free(arguments->items[i].data_type);
        }
    }
    free(arguments->items);
}

void free_statement_left_side(StatementLeftSide *left_side) {
    switch (left_side->tag) {
    case StatementLeftSide_VariableDefinition:
        free(left_side->VariableDefinition.name);
        free(left_side->VariableDefinition.data_type);
        break;
    case StatementLeftSide_Identifier:
        free(left_side->Identifier.name);
        break;
    }
    free(left_side);
}

int copy_function_signature_argument(FunctionSignatureArgument *argument,
                                     FunctionSignatureArgument *copy) {
    copy->name = NULL;
    if (argument->name != NULL) {
        copy->name = strdup(argument->name);
        if (copy->name == NULL) {
            return INTERNAL_ERROR;
        }
    }
    copy->data_type = NULL;
    if (argument->data_type != NULL) {
        copy->data_type = malloc(sizeof(DataType));
        if (copy->data_type == NULL) {
            free(copy->name);
            return INTERNAL_ERROR;
        }
        *copy->data_type = *argument->data_type;
    }
    return 0;
}

int copy_function_signature_arguments(FunctionSignatureArguments *arguments,
                                      FunctionSignatureArguments *copy) {
    copy->items = NULL;
    copy->length = 0;
    copy->capacity = 0;
    for (int i = 0; i < arguments->length; i++) {
        FunctionSignatureArgument argument;
        if (copy_function_signature_argument(&arguments->items[i], &argument) !=
            0) {
            free_function_signature_arguments(copy);
            return INTERNAL_ERROR;
        }
        if (function_signature_arguments_push(copy, argument) != 0) {
            free(argument.name);
            free(argument.data_type);
            free_function_signature_arguments(copy);
            return INTERNAL_ERROR;
        }
    }
    return 0;
}

void free_function_signature(FunctionSignature *signature) {
    free(signature->name);
    free_function_signature_arguments(&signature->args);
    free(signature->return_type);
}

int expect_token(Parser *self, tType type, Token *token) {
    if (next_token(self, token) != 0) {
        return LEXICAL_ANALYSIS_ERROR;
    }
    if (token->type != type) {
        free_token(token);
        return SYNTACTIC_ANALYSIS_ERROR;
    }
    return 0;
}

int expect_keyword(Parser *self, tKeyword keyword, Token *token) {
    if (next_token(self, token) != 0) {
        return LEXICAL_ANALYSIS_ERROR;
    }
    if (token->type != T_KEY_WORD || token->keyword != keyword) {
        free_token(token);
        return SYNTACTIC_ANALYSIS_ERROR;
    }
    return 0;
}

int read_data_type(Parser *self, DataType **data_type) {
    *data_type = NULL;
    Token *peeked;
    if (peek_token(self, &peeked) != 0) {
        return LEXICAL_ANALYSIS_ERROR;
    }
    if (peeked->type != T_COLON) {
        return 0;
    }
    Token colon;
    if (next_token(self, &colon) != 0) {
        return LEXICAL_ANALYSIS_ERROR;
    }
    free_token(&colon);

    Token type_token;
    if (next_token(self, &type_token) != 0) {
        return LEXICAL_ANALYSIS_ERROR;
    }
    DataType declared_type;
    int type_status = data_type_from_token(&type_token, &declared_type);
    free_token(&type_token);
    if (type_status != 0) {
        return type_status;
    }
    *data_type = malloc(sizeof(DataType));
    if (*data_type == NULL) {
        return INTERNAL_ERROR;
    }
    **data_type = declared_type;
    return 0;
}

int data_type_with_value_from_token(Parser *self, const Token *token,
                                    DataTypeWithValue *data_type) {
    int status;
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
            return INTERNAL_ERROR;
        }
        return 0;
    case T_IDENTIFIER:
        if (strcmp(token->value, "true") == 0) {
            data_type->tag = DataTypeWithValue_Boolean;
            data_type->Boolean.value = 1;
            return 0;
        }
        if (strcmp(token->value, "false") == 0) {
            data_type->tag = DataTypeWithValue_Boolean;
            data_type->Boolean.value = 0;
            return 0;
        }
        return SYNTACTIC_ANALYSIS_ERROR;
    case T_LEFT_PAREN: {
        Token close_paren;
        status = expect_token(self, T_RIGHT_PAREN, &close_paren);
        if (status != 0) {
            return status;
        }
        free_token(&close_paren);
        data_type->tag = DataTypeWithValue_Unit;
        return 0;
    }
    default:
        return SYNTACTIC_ANALYSIS_ERROR;
    }
}

int arithmetic_part_from_token(Token *token, ArithmeticPart *arithmetic_part) {
    switch (token->type) {
    case T_DOUBLE:
        arithmetic_part->tag = ArithmeticPart_Double;
        arithmetic_part->Double.value = strtof(token->value, NULL);
        return 0;
    case T_IDENTIFIER: {
        if (strcmp(token->value, "true") == 0) {
            arithmetic_part->tag = ArithmeticPart_Boolean;
            arithmetic_part->Boolean.value = 1;
            return 0;
        }
        if (strcmp(token->value, "false") == 0) {
            arithmetic_part->tag = ArithmeticPart_Boolean;
            arithmetic_part->Boolean.value = 0;
            return 0;
        }
        char *name = strdup(token->value);
        if (name == NULL) {
            return INTERNAL_ERROR;
        }
        arithmetic_part->tag = ArithmeticPart_Identifier;
        arithmetic_part->Identifier.name = name;
        return 0;
    }
    case T_INTEGER:
        arithmetic_part->tag = ArithmeticPart_Int;
        arithmetic_part->Int.value = (int)strtol(token->value, NULL, 10);
        return 0;
    case T_STRING:
        arithmetic_part->tag = ArithmeticPart_String;
        arithmetic_part->String.value = strdup(token->value);
        if (arithmetic_part->String.value == NULL) {
            return INTERNAL_ERROR;
        }
        return 0;
    default:
        return SYNTACTIC_ANALYSIS_ERROR;
    }
}

/**
 * @brief Spotřebuje další token, pokud je koncem řádku.
 *
 * Poslední řádek souboru nemusí mít konec řádku.
 *
 * @param self Parser
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR při lexikální chybě
 */
static int expect_line_end(Parser *self) {
    Token *peeked;
    if (peek_token(self, &peeked) != 0) {
        return LEXICAL_ANALYSIS_ERROR;
    }
    if (peeked->type == T_LF) {
        Token end_of_statement;
        if (next_token(self, &end_of_statement) != 0) {
            return LEXICAL_ANALYSIS_ERROR;
        }
        free_token(&end_of_statement);
    }
    return 0;
}

int parse(Parser *self) {
    int status;
    AstPart import;
    status = parse_import(self, &import);
    if (status != 0) {
        return status;
    }
    if (ast_push(self, import) != 0) {
        free_ast_part(&import);
        return INTERNAL_ERROR;
    }

    status = expect_line_end(self);
    if (status != 0) {
        return status;
    }
    self->indent = 0;
    while (1) {
        Token def;
        if (next_token(self, &def) != 0) {
            return LEXICAL_ANALYSIS_ERROR;
        }
        if (def.type == T_EOF) {
            free_token(&def);
            break;
        }
        int is_main = def.type == T_AT;
        if (!is_main && (def.type != T_KEY_WORD || def.keyword != KW_def)) {
            free_token(&def);
            return SYNTACTIC_ANALYSIS_ERROR;
        }
        free_token(&def);

        if (is_main) {
            Token main_identifier;
            status = expect_token(self, T_IDENTIFIER, &main_identifier);
            if (status != 0) {
                return status;
            }
            int is_main_name = strcmp(main_identifier.value, "main") == 0;
            free_token(&main_identifier);
            if (!is_main_name) {
                return SYNTACTIC_ANALYSIS_ERROR;
            }
            // anotace @main může být na samostatném řádku před def
            status = expect_line_end(self);
            if (status != 0) {
                return status;
            }
        }

        AstPart function;
        status = parse_function(self, is_main, &function);
        if (status != 0) {
            return status;
        }
        if (ast_push(self, function) != 0) {
            free_ast_part(&function);
            return INTERNAL_ERROR;
        }

        status = expect_line_end(self);
        if (status != 0) {
            return status;
        }
        self->indent = 0;
    }
    int result = analyze_ast(self, &self->ast);

    if (result != 0) {
        return result;
    }
    if (main_count < 1) {
        return UNDEFINED_SEMANTICS;
    }
    return 0;
}

int parse_import(Parser *self, AstPart *ast_part) {
    int status;
    Token *leading;
    if (peek_token(self, &leading) != 0) {
        return LEXICAL_ANALYSIS_ERROR;
    }
    while (leading->type == T_INDENT) {
        Token indent_token;
        if (next_token(self, &indent_token) != 0) {
            return LEXICAL_ANALYSIS_ERROR;
        }
        free_token(&indent_token);
        if (peek_token(self, &leading) != 0) {
            return LEXICAL_ANALYSIS_ERROR;
        }
    }

    Token import_token;
    status = expect_keyword(self, KW_import, &import_token);
    if (status != 0) {
        return status;
    }
    free_token(&import_token);

    Token identifier;
    status = expect_token(self, T_IDENTIFIER, &identifier);
    if (status != 0) {
        return status;
    }
    char *name = strdup(identifier.value);
    free_token(&identifier);
    if (name == NULL) {
        return INTERNAL_ERROR;
    }

    Token next;
    if (next_token(self, &next) != 0) {
        free(name);
        return LEXICAL_ANALYSIS_ERROR;
    }
    if (next.type == T_DOT) {
        free_token(&next);
        Token asterisk;
        status = expect_token(self, T_MULTIPLY, &asterisk);
        if (status != 0) {
            free(name);
            return status;
        }
        free_token(&asterisk);
        char *glob_name = realloc(name, strlen(name) + 3);
        if (glob_name == NULL) {
            free(name);
            return INTERNAL_ERROR;
        }
        strcat(glob_name, ".*");
        name = glob_name;
    } else if (next.type == T_EOF || next.type == T_LF) {
        free_token(&next);
    } else {
        free_token(&next);
        free(name);
        return SYNTACTIC_ANALYSIS_ERROR;
    }

    ast_part->tag = Import;
    ast_part->Import.name = name;
    return 0;
}
