//! Disclosure
//!
//! This file was generated using an LLM - this comment is not, but the content
//! of this file is. It is only used for debugging purposes

#ifndef DEBUG_H
#define DEBUG_H

#include "hashtable.h"
#include "parser.h"
#include "symtable.h"
#include <stdio.h>

void debug_int(FILE *out, int value, int indent);
void debug_str(FILE *out, const char *value, int indent);
void debug_token(FILE *out, const Token *value, int indent);
void debug_data_type(FILE *out, const DataType *value, int indent);
void debug_data_type_with_value(FILE *out, const DataTypeWithValue *value,
                                int indent);
void debug_variable_data_type(FILE *out, const VariableDataType *value,
                              int indent);
void debug_function_signature_argument(FILE *out,
                                       const FunctionSignatureArgument *value,
                                       int indent);
void debug_function_call_argument(FILE *out, const FunctionCallArgument *value,
                                  int indent);
void debug_function_signature(FILE *out, const FunctionSignature *value,
                              int indent);
void debug_operation(FILE *out, const Operation *value, int indent);
void debug_symbol(FILE *out, const Symbol *value, int indent);
void debug_hashtable(FILE *out, const HashTable *value, int indent);
void debug_statement_left_side(FILE *out, const StatementLeftSide *value,
                               int indent);
void debug_arithmetic_part(FILE *out, const ArithmeticPart *value, int indent);
void debug_ast_part(FILE *out, const AstPart *value, int indent);
void debug_ast_parts(FILE *out, const Ast *value, int indent);
void debug_ast(FILE *out, const Ast *value, int indent);

#ifdef NDEBUG
#define DBG(value) ((void)0)
#else
#define DBG(value)                                                             \
    do {                                                                       \
        fprintf(stderr, "[%s:%d] %s = ", __FILE__, __LINE__, #value);          \
        _Generic((value),                                                      \
            int: debug_int,                                                    \
            short: debug_int,                                                  \
            char *: debug_str,                                                 \
            const char *: debug_str,                                           \
            Token *: debug_token,                                              \
            const Token *: debug_token,                                        \
            DataType *: debug_data_type,                                       \
            const DataType *: debug_data_type,                                 \
            DataTypeWithValue *: debug_data_type_with_value,                   \
            const DataTypeWithValue *: debug_data_type_with_value,             \
            VariableDataType *: debug_variable_data_type,                      \
            const VariableDataType *: debug_variable_data_type,                \
            FunctionSignatureArgument *: debug_function_signature_argument,    \
            const FunctionSignatureArgument                                    \
                *: debug_function_signature_argument,                          \
            FunctionCallArgument *: debug_function_call_argument,              \
            const FunctionCallArgument *: debug_function_call_argument,        \
            StatementLeftSide *: debug_statement_left_side,                    \
            const StatementLeftSide *: debug_statement_left_side,              \
            FunctionSignature *: debug_function_signature,                     \
            const FunctionSignature *: debug_function_signature,               \
            Operation *: debug_operation,                                      \
            const Operation *: debug_operation,                                \
            Symbol *: debug_symbol,                                            \
            const Symbol *: debug_symbol,                                      \
            HashTable *: debug_hashtable,                                      \
            const HashTable *: debug_hashtable,                                \
            ArithmeticPart *: debug_arithmetic_part,                           \
            const ArithmeticPart *: debug_arithmetic_part,                     \
            AstPart *: debug_ast_part,                                         \
            const AstPart *: debug_ast_part,                                   \
            Ast *: debug_ast,                                                  \
            const Ast *: debug_ast)(stderr, (value), 0);                       \
        fputc('\n', stderr);                                                   \
    } while (0)
#endif

#endif
