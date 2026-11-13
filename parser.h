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

#define OPEN_PAREN_PRECEDENCE (255)

typedef struct {
    Ast ast;
    Token peeked;
    int peeked_status;
    int has_peeked;
    short indent;
    HashTable hash_table;
    short main_found;
} Parser;

typedef struct {
    int is_main;
    // NOTE: this can probably be dropped because, afaik, functions cannot be
    // declared anywhere except indent 0
    short indent;
    char *name;
    FunctionArguments args;
    DataType return_type;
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
    Operation_Less,
    Operation_LessEqual,
    Operation_Greater,
    Operation_GreaterEqual,
    Operation_NotEqual,
    Operation_Equal,
    Operation_Or,
    Operation_And,
} Operation;

typedef enum {
    ArithmeticPart_Operation,
    ArithmeticPart_Int,
    ArithmeticPart_Double,
    ArithmeticPart_String,
    ArithmeticPart_Identifier,
    ArithmeticPart_FunctionCall,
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
            char *value;
        } String;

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
            char *name;
            FunctionArguments arguments;
        } FunctionCall;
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
    Unit,
    If,
    While,
    Less,
    GreaterEqual,
    LessEqual,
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
        } If;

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

int operation_compare(Operation operation, Operation other);

int operation_from_token(const Token *token, Operation *operation);

short precedence_from_operation(Operation operation);

int data_type_from_token(const Token *token, DataType *data_type);

int function_arguments_push(FunctionArguments *self, FunctionArgument argument);

void free_ast_vec(Ast *ast);

void free_ast_part(AstPart *ast_part);

void free_arithmetic_part(ArithmeticPart *arithmetic_part);

void free_function_arguments(FunctionArguments *arguments);

int create_function_argument_variable_value(
    VariableValue *variable_value,
    FunctionArgumentDataType **function_argument_data_type);

int create_function_argument_arithmetic_part(
    ArithmeticPart *arithmetic_part,
    FunctionArgumentDataType **function_argument_data_type);

void free_function_argument_data_type(
    FunctionArgumentDataType *function_argument_data_type);

int copy_arithmetic_part(ArithmeticPart *arithmetic_part, ArithmeticPart *copy);

int copy_function_argument(FunctionArgument *argument, FunctionArgument *copy);

int copy_function_arguments(FunctionArguments *arguments,
                            FunctionArguments *copy);

void free_function_signature(FunctionSignature *signature);

int parse_unknown(Parser *self, Token *next, AstPart *ast_part);

int parse_function(Parser *self, int is_main, AstPart *ast_part);

int parse_import(Parser *self, AstPart *ast_part);

int parse_statement(Parser *self, char *name, int *variable_mutability,
                    AstPart *ast_part);

int parse_while(Parser *self, AstPart *ast_part);

int parse_if(Parser *self, AstPart *ast_part);

int parse_arithmetics(Parser *self, char *precalculated_left_side,
                      short precedence,
                      int (*breaking_token_condition)(Token *),
                      ArithmeticPart *arithmetic_part);

int expect_token(Parser *self, tType type, Token *token);

int expect_keyword(Parser *self, tKeyword keyword, Token *token);

int expect_indent(Parser *self);

int read_data_type(Parser *self, DataType **data_type);

int data_type_with_value_from_token(Parser *self, const Token *token,
                                    DataTypeWithValue *data_type);

int copy_data_type_with_value(DataTypeWithValue *value,
                              DataTypeWithValue *copy);

void free_data_type_with_value(DataTypeWithValue *data_type);

int create_unknown_variable_value(DataType *data_type,
                                  VariableValue **variable_value);

int copy_variable_value(VariableValue *value, VariableValue **copy);

void free_variable_value(VariableValue *variable_value);

int arithmetic_part_from_token(Parser *self, Token *token,
                               ArithmeticPart *arithmetic_part);

int hashtable_entry_from_function_signature(FunctionSignature *signature,
                                            HashtableEntry **entry);

#endif
