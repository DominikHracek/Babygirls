// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

#include "hashtable.h"
#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// https://en.wikipedia.org/wiki/Fowler-Noll-Vo_hash_function
#define FNV_OFFSET_BASIS ((unsigned long long)0xcbf29ce484222325ULL)
// https://en.wikipedia.org/wiki/Fowler-Noll-Vo_hash_function
#define FNV_PRIME ((unsigned long long)0x100000001b3ULL)
#define HASH_TABLE_SIZE (4096)

// https://en.wikipedia.org/wiki/Fowler-Noll-Vo_hash_function
typedef struct {
    unsigned long long inner_state;
} TokenHasher;

static TokenHasher token_hasher_new(void) {
    TokenHasher hasher;
    hasher.inner_state = FNV_OFFSET_BASIS;
    return hasher;
}

static unsigned long long token_hasher_finish(TokenHasher *self) {
    return self->inner_state;
}

static void token_hasher_write(TokenHasher *self, unsigned char *bytes,
                               size_t length) {
    for (size_t i = 0; i < length; i++) {
        self->inner_state ^= (unsigned long long)bytes[i];
        self->inner_state *= FNV_PRIME;
    }
}

static unsigned long long hash_key(char *key) {
    TokenHasher hasher = token_hasher_new();
    token_hasher_write(&hasher, (unsigned char *)key, strlen(key));
    return token_hasher_finish(&hasher);
}

int clone_hashtable_entry(HashtableEntry *entry, HashtableEntry **copy) {
    *copy = malloc(sizeof(HashtableEntry));
    if (*copy == NULL) {
        return 1;
    }
    (*copy)->mut = entry->mut;
    (*copy)->name = strdup(entry->name);
    if ((*copy)->name == NULL) {
        free(*copy);
        *copy = NULL;
        return 1;
    }
    if (copy_variable_value(entry->data_type, &(*copy)->data_type) != 0) {
        free((*copy)->name);
        free(*copy);
        *copy = NULL;
        return 1;
    }
    (*copy)->indent = entry->indent;
    return 0;
}

void free_hashtable_entry(HashtableEntry *entry) {
    free(entry->name);
    if (entry->data_type != NULL) {
        free_variable_value(entry->data_type);
    }
    free(entry);
}

HashTable hashtable_new(void) {
    HashTable hashtable;
    hashtable.items = calloc(HASH_TABLE_SIZE, sizeof(HashtableEntry *));
    return hashtable;
}

void hashtable_free(HashTable *self) {
    for (size_t i = 0; i < HASH_TABLE_SIZE; i++) {
        if (self->items[i] != NULL) {
            free_hashtable_entry(self->items[i]);
        }
    }
    free(self->items);
}

int hashtable_get_index(HashTable *self, char *key, long *index) {
    long found_index;
    hashtable_get(self, key, &found_index);

    *index = found_index;
    if ((size_t)found_index < HASH_TABLE_SIZE) {
        return 0;
    }
    return 1;
}

HashtableEntry *hashtable_get(HashTable *self, char *key, long *index) {
    unsigned long long hash = hash_key(key);
    long found_index = (long)(hash % HASH_TABLE_SIZE);

    // find first matching element
    while (self->items[found_index] != NULL &&
           strcmp(self->items[found_index]->name, key) != 0) {
        found_index = (found_index + 1) % HASH_TABLE_SIZE;
    }

    // find last matching element as get returns the last element (shadowing)
    // and insert inserts after the next element
    while (self->items[found_index] != NULL &&
           strcmp(self->items[found_index]->name, key) == 0) {
        found_index = (found_index + 1) % HASH_TABLE_SIZE;
    }

    // we go one slot after the last element in the while loop above so when we
    // find the last element, we need to subtract one to get to the actual last
    // element
    found_index -= 1;

    *index = found_index;
    return self->items[found_index];
}

void hashtable_insert(HashTable *self, HashtableEntry *key) {
    char *name = key->name;
    long found_index;
    hashtable_get(self, name, &found_index);
    size_t index = (size_t)found_index;

    if (self->items[index] != NULL) {
        free_hashtable_entry(self->items[index]);
    }
    self->items[index] = key;
}

int hashtable_delete(HashTable *self, char *key) {
    long found_index;
    HashtableEntry *variable = hashtable_get(self, key, &found_index);
    size_t index = (size_t)found_index;
    if (variable == NULL) {
        return 0;
    }

    while (1) {
        if (index + 1 >= HASH_TABLE_SIZE) {
            fprintf(stderr,
                    "panicked: index out of bounds: the len is %d but the "
                    "index is %zu: %s:%d\n",
                    HASH_TABLE_SIZE, index + 1, __FILE__, __LINE__);
            abort();
        }
        HashtableEntry *next = self->items[index + 1];
        self->items[index + 1] = NULL;
        if (next == NULL) {
            break;
        }
        if (self->items[index] != NULL) {
            free_hashtable_entry(self->items[index]);
        }
        self->items[index] = next;
        index += 1;
    }
    return 0;
}

void hashtable_replace(HashTable *self, char *name,
                       HashtableEntry *left_size_variable) {
    long found_index;
    hashtable_get(self, name, &found_index);
    size_t index = (size_t)found_index;

    if (self->items[index] != NULL) {
        free_hashtable_entry(self->items[index]);
    }
    self->items[index] = left_size_variable;
}
