#ifndef HASHTABLE_H
#define HASHTABLE_H

#include "scanner.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    Token **items;
    size_t length;
    long possible_states;
} HashTable;

HashTable hashtable_new(void);

void hashtable_free(HashTable *self);

int hashtable_get(HashTable *self, Token *key, long *index);

int hashtable_insert(HashTable *self, Token key);

int hashtable_delete(HashTable *self, Token *key);

#endif
