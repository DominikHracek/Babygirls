#ifndef HASHTABLE_H
#define HASHTABLE_H

#include <stddef.h>
#include <stdint.h>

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

typedef enum {
    HashtableEntry_Variable,
    HashtableEntry_FunctionSignature,
    HashtableEntry_FunctionCall,
} HashtableEntryTag;

typedef struct {
    HashtableEntryTag tag;
    union {
        struct {
            int mut;
            char *name;
            VariableDataType *data_type;
            short indent;
        } Variable;

        struct {
            int is_main;
            char *name;
            FunctionSignatureArguments arguments;
            DataType return_type;
            // NOTE: is this needed? can it be a different indentation level
            // than 0?
            short indent;
        } FunctionSignature;

        struct {
            char *name;
            FunctionCallArguments arguments;
        } FunctionCall;
    };
} HashtableEntry;

typedef struct {
    HashtableEntry **items;
    size_t length;
} HashTable;

int hashtable_new(HashTable *self);

void hashtable_free(HashTable *self);

HashtableEntry *hashtable_get(HashTable *self, char *key, long *index);

void hashtable_insert(HashTable *self, HashtableEntry *key);

int hashtable_delete(HashTable *self, char *key);

void hashtable_replace(HashTable *self, char *name,
                       HashtableEntry *left_size_variable);

void free_hashtable_entry(HashtableEntry *entry);

#endif
