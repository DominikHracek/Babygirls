#ifndef HASHTABLE_H
#define HASHTABLE_H

#include <stddef.h>
#include <stdint.h>

typedef struct VariableValue VariableValue;

typedef struct {
    int mut;
    char *name;
    VariableValue *data_type;
    short indent;
} HashtableEntry;

// TODO: change it to be heap allocated and fix moving elements when stretching
// the size of the vec - means this needs to be changed to be a vec
typedef struct {
    HashtableEntry **items;
    size_t length;
} HashTable;

HashTable hashtable_new(void);

void hashtable_free(HashTable *self);

HashtableEntry *hashtable_get(HashTable *self, char *key, long *index);

void hashtable_insert(HashTable *self, HashtableEntry *key);

int hashtable_delete(HashTable *self, char *key);

void hashtable_replace(HashTable *self, char *name,
                       HashtableEntry *left_size_variable);

int clone_hashtable_entry(HashtableEntry *entry, HashtableEntry **copy);

void free_hashtable_entry(HashtableEntry *entry);

#endif
