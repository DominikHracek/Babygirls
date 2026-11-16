#ifndef SYMTABLE_H
#define SYMTABLE_H

#include "parser.h"

typedef enum {
    Symbol_Variable,
    Symbol_FunctionSignature,
    Symbol_FunctionCall,
} SymbolTag;

typedef struct {
    SymbolTag tag;
    union {
        struct {
            int mut;
            char *name;
            VariableDataType *data_type;
            short indent;
        } Variable;

        struct {
            int is_main;
            // NOTE: this can probably be dropped because, afaik, functions
            // cannot be declared anywhere except indent 0
            short indent;
            char *name;
            FunctionSignatureArguments args;
            DataType return_type;
        } FunctionSignature;

        struct {
            char *name;
            FunctionCallArguments arguments;
        } FunctionCall;
    };
} Symbol;

int symtable_new(Symtable **self);

void symtable_free(Symtable *self);

int symtable_insert(Symtable *self, Symbol *symbol);

Symbol *symtable_get(Symtable *self, char *name);

int symtable_enter_scope(Symtable *self);

void symtable_leave_scope(Symtable *self);

int symbol_from_function_signature(FunctionSignature *signature,
                                   Symbol **symbol);

#endif
