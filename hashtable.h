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

typedef struct {
    HashtableEntry **items;
} HashTable;

HashTable hashtable_new(void);

void hashtable_free(HashTable *self);

int hashtable_get_index(HashTable *self, char *key, long *index);

HashtableEntry *hashtable_get(HashTable *self, char *key, long *index);

void hashtable_insert(HashTable *self, HashtableEntry *key);

int hashtable_delete(HashTable *self, char *key);

void hashtable_replace(HashTable *self, char *name,
                       HashtableEntry *left_size_variable);

int clone_hashtable_entry(HashtableEntry *entry, HashtableEntry **copy);

void free_hashtable_entry(HashtableEntry *entry);

#endif
