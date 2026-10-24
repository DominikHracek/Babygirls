#ifndef PARSER_H
#define PARSER_H

#include "hashtable.h"
#include "scanner.h"
#include <iso646.h>
#include <stdlib.h>

typedef struct AstPart AstPart;

typedef struct {
    AstPart *parts;
    int length;
    int capacity;
} Ast;

typedef struct {
    Ast ast;
    Token peeked;
    int peeked_status;
    int has_peeked;
    short indent;
    HashTable hash_table;
} Parser;

typedef enum {
    DataType_Int,
    DataType_String,
    DataType_Double,
    DataType_Unit,
} DataType;

typedef struct {
    char *name;
    DataType data_type;
} FunctionArgument;

typedef struct {
    FunctionArgument *items;
    int length;
    int capacity;
} FunctionArguments;

typedef struct {
    char *name;
    FunctionArguments *args;
    DataType *return_type;
} FunctionSignature;

typedef enum {
    DataTypeWithValue_Int,
    DataTypeWithValue_String,
    DataTypeWithValue_Double,
    DataTypeWithValue_Unit,
} DataTypeWithValueTag;

typedef struct {
    DataTypeWithValueTag tag;
    union {
        struct {
            int value;
        } Int;

        struct {
            char *value;
        } String;

        struct {
            float value;
        } Double;
    };
} DataTypeWithValue;

typedef enum {
    Known,
    Unknown,
} VariableValueTag;

typedef struct {
    VariableValueTag tag;
    union {
        DataTypeWithValue Known;
        DataType Unknown;
    };
} VariableValue;

typedef enum {
    Function,
    Import,
    Variable,
} AstPartTag;

struct AstPart {
    AstPartTag tag;
    union {
        struct {
            FunctionSignature signature;
            Ast body;
        } Function;

        struct {
            char *name;
        } Import;

        struct {
            int mut;
            char *name;
            VariableValue *data_type;
            short indent;
        } Variable;
    };
};

int parse(Parser *self);

void free_parser(Parser *self);

int ast_push(Parser *self, AstPart astpart);

int ast_vec_push(Ast *ast, AstPart ast_part);

int init_parser(Parser *self);

int next_token(Parser *self, Token *token);

int peek_token(Parser *self, Token **token);

int token_to_string(const Token *token, char **string);

int token_equals(const Token *left, const Token *right);

int data_type_from_token(const Token *token, DataType *data_type);

int function_arguments_push(FunctionArguments *self, FunctionArgument argument);

void free_ast_vec(Ast *ast);

void free_ast_part(AstPart *ast_part);

void free_function_arguments(FunctionArguments *arguments);

void free_function_signature(FunctionSignature *signature);

int parse_unknown(Parser *self, Token *next, AstPart *ast_part);

int parse_function(Parser *self, AstPart *ast_part);

int parse_import(Parser *self, AstPart *ast_part);

int parse_variable(Parser *self, int mut, AstPart *ast_part);

int expect_token(Parser *self, tType type, Token *token);

int expect_keyword(Parser *self, tKeyword keyword, Token *token);

DataType data_type_from_data_type_with_value(const DataTypeWithValue *value);

int data_type_with_value_from_token(Parser *self, const Token *token,
                                    DataTypeWithValue *data_type);

void free_data_type_with_value(DataTypeWithValue *data_type);

int create_known_variable_value(DataTypeWithValue data_type,
                                VariableValue **variable_value);

int create_unknown_variable_value(DataType *data_type,
                                  VariableValue **variable_value);

void free_variable_value(VariableValue *variable_value);

#endif
