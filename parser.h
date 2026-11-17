#ifndef PARSER_H
#define PARSER_H

#include "scanner.h"
#include <iso646.h>
#include <stdlib.h>

typedef struct VariableDataType VariableDataType;

typedef struct ArithmeticPart ArithmeticPart;

typedef enum {
    DataType_Any,
    DataType_Int,
    DataType_String,
    DataType_Double,
    DataType_Unit,
} DataType;

typedef struct {
    char *name;
    DataType *data_type;
} FunctionSignatureArgument;

typedef struct {
    FunctionSignatureArgument *items;
    int length;
    int capacity;
} FunctionSignatureArguments;

typedef struct {
    char *name;
    ArithmeticPart *data_type;
} FunctionCallArgument;

typedef struct {
    FunctionCallArgument *items;
    int length;
    int capacity;
} FunctionCallArguments;

typedef struct Symtable Symtable;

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
    Symtable *symtable;
    short main_found;
} Parser;

typedef struct {
    int is_main;
    char *name;
    FunctionSignatureArguments args;
    DataType return_type;
} FunctionSignature;

typedef enum {
    StatementBeginning_Identifier,
    StatementBeginning_Mutability,
} StatementBeginningTag;

typedef struct {
    StatementBeginningTag tag;
    union {
        struct {
            char *name;
        } Identifier;

        struct {
            int mutable;
        } Mutability;
    };
} StatementBeginning;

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
} VariableDataTypeTag;

struct VariableDataType {
    VariableDataTypeTag tag;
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
        } Identifier;

        // BUG: probably remove as this can be expressed with the Identifier
        // above, therefore this is probably not needed
        // A return type of a function is the same as the `data_type` field of
        // the Identifier enum variant above
        struct {
            char *name;
            FunctionCallArguments arguments;
        } FunctionCall;
    };
};

typedef enum {
    StatementLeftSide_VariableDefinition,
    StatementLeftSide_Identifier,
} StatementLeftSideTag;

typedef struct {
    StatementLeftSideTag tag;
    union {
        struct {
            char *name;
            DataType *data_type;
            int mutability;
        } VariableDefinition;

        struct {
            char *name;
        } Identifier;
    };
} StatementLeftSide;

typedef struct IfStatement IfStatement;

typedef struct Else Else;

typedef enum {
    Else_Else_Statement,
    Else_ElseIf,
} ElseTag;

struct IfStatement {
    AstPart *condition;
    Ast body;
    Else *else_statement;
};

struct Else {
    ElseTag tag;
    union {
        struct {
            Ast body;
        } Else_Statement;

        IfStatement *ElseIf;
    };
};

typedef enum {
    Function,
    Import,
    If,
    While,
    Statement,
    Arithmetic,
    Return,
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

        IfStatement If;

        struct {
            AstPart *condition;
            Ast body;
        } While;

        struct {
            // PERF: change to `&` later
            StatementLeftSide *left_side;
            ArithmeticPart right_side;
        } Statement;

        ArithmeticPart Arithmetic;

        struct {
            ArithmeticPart expression;
        } Return;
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

int function_signature_arguments_push(FunctionSignatureArguments *self,
                                      FunctionSignatureArgument argument);

int function_call_arguments_push(FunctionCallArguments *self,
                                 FunctionCallArgument argument);

void free_ast_vec(Ast *ast);

void free_ast_part(AstPart *ast_part);

void free_if(IfStatement *if_statement);

void free_else(Else *else_statement);

void free_arithmetic_part(ArithmeticPart *arithmetic_part);

void free_function_signature_arguments(FunctionSignatureArguments *arguments);

void free_function_call_arguments(FunctionCallArguments *arguments);

void free_statement_left_side(StatementLeftSide *left_side);

int copy_function_signature_argument(FunctionSignatureArgument *argument,
                                     FunctionSignatureArgument *copy);

int copy_function_signature_arguments(FunctionSignatureArguments *arguments,
                                      FunctionSignatureArguments *copy);

void free_function_signature(FunctionSignature *signature);

int parse_function(Parser *self, int is_main, AstPart *ast_part);

int parse_import(Parser *self, AstPart *ast_part);

int parse_statement(Parser *self, StatementBeginning statement_beginning,
                    AstPart *ast_part);

int parse_body(Parser *self, short closing_indent, Ast *body);

int parse_while(Parser *self, AstPart *ast_part);

int parse_if(Parser *self, IfStatement *if_statement);

int parse_arithmetics(Parser *self, char *precalculated_left_side,
                      short precedence,
                      int (*breaking_token_condition)(Token *),
                      ArithmeticPart *arithmetic_part);

int expect_token(Parser *self, tType type, Token *token);

int expect_keyword(Parser *self, tKeyword keyword, Token *token);

int read_data_type(Parser *self, DataType **data_type);

int data_type_with_value_from_token(Parser *self, const Token *token,
                                    DataTypeWithValue *data_type);

void free_data_type_with_value(DataTypeWithValue *data_type);

int create_unknown_variable_data_type(DataType *data_type,
                                      VariableDataType **variable_data_type);

void free_variable_data_type(VariableDataType *variable_data_type);

int arithmetic_part_from_token(Parser *self, Token *token,
                               ArithmeticPart *arithmetic_part);

#endif
