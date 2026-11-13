#ifndef HASHTABLE_H
#define HASHTABLE_H

#include <stddef.h>
#include <stdint.h>

typedef struct VariableValue VariableValue;

typedef struct ArithmeticPart ArithmeticPart;

typedef enum {
    DataType_Any,
    DataType_Int,
    DataType_String,
    DataType_Double,
    DataType_Unit,
} DataType;

typedef enum {
    FunctionArgumentDataType_VariableValue,
    FunctionArgumentDataType_ArithmeticPart,
} FunctionArgumentDataTypeTag;

typedef struct {
    FunctionArgumentDataTypeTag tag;
    union {
        VariableValue *VariableValue;
        ArithmeticPart *ArithmeticPart;
    };
} FunctionArgumentDataType;

typedef struct {
    char *name;
    FunctionArgumentDataType *data_type;
} FunctionArgument;

typedef struct {
    FunctionArgument *items;
    int length;
    int capacity;
} FunctionArguments;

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
            VariableValue *data_type;
            short indent;
        } Variable;

        struct {
            char *name;
            FunctionArguments arguments;
            DataType return_type;
            // NOTE: is this needed? can it be a different indentation level
            // than 0?
            short indent;
        } FunctionSignature;

        struct {
            char *name;
            FunctionArguments arguments;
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
