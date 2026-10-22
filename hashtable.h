#ifndef HASHTABLE_H
#define HASHTABLE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    char *name;
    short indent;
} Identifier;

typedef struct {
    Identifier **items;
    size_t length;
    size_t capacity;
} HashTable;

HashTable hashtable_new(void);

void hashtable_free(HashTable *self);

int hashtable_get(HashTable *self, char *key, long *index);

short *hashtable_get_indent(HashTable *self, char *key);

int hashtable_insert(HashTable *self, char *key, short indent);

int hashtable_delete(HashTable *self, char *key);

#endif
