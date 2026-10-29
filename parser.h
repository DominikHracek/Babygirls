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
    int main_found;
} Parser;

typedef enum {
    DataType_Int,
    DataType_String,
    DataType_Double,
    DataType_Unit,
} DataType;

typedef struct {
    tType type;
    char *name;
    DataType *data_type;
} FunctionArgument;

typedef struct {
    FunctionArgument *items;
    int length;
    int capacity;
} FunctionArguments;

typedef struct {
    int is_main;
    // NOTE: this can probably be dropped because, afaik, functions cannot be
    // declared anywhere except indent 0
    short indent;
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

struct VariableValue {
    VariableValueTag tag;
    union {
        DataTypeWithValue Known;
        DataType Unknown;
    };
};

typedef enum {
    Operation_Addition,
    Operation_Subtraction,
    Operation_Multiplication,
    Operation_Division,
    // NOTE: this should probably be Less/LessEqual
    Operation_Less,
    // NOTE: this should probably be Greater/GreaterEqual
    Operation_Greater,
    // TODO: add
    // Equal // ==
} Operation;

typedef struct ArithmeticPart ArithmeticPart;

typedef enum {
    ArithmeticPart_Operation,
    ArithmeticPart_Int,
    ArithmeticPart_Double,
    ArithmeticPart_Identifier,
    ArithmeticPart_Function,
    // TODO: check if this is possible to happen and is correct - maybe a
    // problem for semantic analysis?
    ArithmeticPart_Unit,
} ArithmeticPartTag;

struct ArithmeticPart {
    ArithmeticPartTag tag;
    union {
        // PERF: change to & instead of a box
        // all references to any AstPart in the parser are valid for the entire
        // lifetime of the Parser
        struct {
            Operation operation;
            ArithmeticPart *left_side;
            ArithmeticPart *right_side;
        } Operation;

        struct {
            int value;
        } Int;

        struct {
            float value;
        } Double;

        struct {
            char *name;
            // TODO: can this be unknown? It doesn't make sense for it to not
            // be known, maybe unless to be inferred, check if can be changed to
            // `DataType`
            DataType *data_type;
        } Identifier;

        // BUG: probably remove as this can be expressed with the Identifier
        // above, therefore this is probably not needed
        // A return type of a function is the same as the `data_type` field of
        // the Identifier enum variant above
        struct {
            // BUG: same as above, probably to be removed
            FunctionSignature signature;
        } Function;
    };
};

typedef enum {
    Function,
    Import,
    Variable,
    Greater,
    Int,
    Double,
    String,
    While,
    Less,
    GreaterEqual,
    LessEqual,
    Unit,
    Statement,
    Arithmetic,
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

        struct {
            int value;
        } Int;

        struct {
            float value;
        } Double;

        struct {
            char *value;
        } String;

        struct {
            AstPart *condition;
            Ast body;
        } While;

        struct {
            // PERF: change to `&` later
            HashtableEntry *left_side;
            ArithmeticPart right_side;
        } Statement;

        ArithmeticPart Arithmetic;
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

void free_arithmetic_part(ArithmeticPart *arithmetic_part);

void free_function_arguments(FunctionArguments *arguments);

void free_function_signature(FunctionSignature *signature);

int parse_unknown(Parser *self, Token *next, AstPart *ast_part);

int parse_function(Parser *self, int is_main, AstPart *ast_part);

int parse_import(Parser *self, AstPart *ast_part);

int parse_immutable_variable(Parser *self, AstPart *ast_part);

int parse_mutable_variable(Parser *self, AstPart *ast_part);

int parse_identifier(Parser *self, Token *next, char *name, DataType *data_type,
                     AstPart *ast_part);

int parse_statement(Parser *self, Token *identifier, DataType *left_data_type,
                    ArithmeticPart *right_side);

int parse_while(Parser *self, AstPart *ast_part);

int expect_token(Parser *self, tType type, Token *token);

int expect_keyword(Parser *self, tKeyword keyword, Token *token);

int expect_indent(Parser *self);

int read_data_type(Parser *self, DataType **data_type);

int copy_data_type(DataType *data_type, DataType **copy);

DataType data_type_from_data_type_with_value(const DataTypeWithValue *value);

int data_type_with_value_from_token(Parser *self, const Token *token,
                                    DataTypeWithValue *data_type);

int copy_data_type_with_value(DataTypeWithValue *value,
                              DataTypeWithValue *copy);

void free_data_type_with_value(DataTypeWithValue *data_type);

int create_known_variable_value(DataTypeWithValue data_type,
                                VariableValue **variable_value);

int create_unknown_variable_value(DataType *data_type,
                                  VariableValue **variable_value);

int copy_variable_value(VariableValue *value, VariableValue **copy);

void free_variable_value(VariableValue *variable_value);

int arithmetic_part_from_token(Parser *self, Token *token,
                               ArithmeticPart *arithmetic_part);

void ast_part_from_hashtable_entry(HashtableEntry *entry, AstPart *ast_part);

#endif
