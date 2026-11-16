#ifndef HASHTABLE_H
#define HASHTABLE_H

#define HASH_TABLE_SIZE (128)

typedef struct {
    char *name;
    void *symbol_data_type;
} Item;

// TODO: change it to be heap allocated and fix moving elements when stretching
// the size of the array
typedef struct {
    Item *items[HASH_TABLE_SIZE];
} HashTable;

void hashtable_new(HashTable *self);

void hashtable_free(HashTable *self, void (*free_value)(void *));

Item *hashtable_get(HashTable *self, char *key);

int hashtable_insert(HashTable *self, Item *key);

#endif
