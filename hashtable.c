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

static void add_builtin_function(HashTable *self, char *name) {
    HashtableEntry *entry = malloc(sizeof(HashtableEntry));
    if (entry == NULL) {
        fprintf(stderr, "panicked: memory allocation failed: %s:%d\n", __FILE__,
                __LINE__);
        abort();
    }
    entry->mut = 0;
    entry->name = strdup(name);
    if (entry->name == NULL) {
        fprintf(stderr, "panicked: memory allocation failed: %s:%d\n", __FILE__,
                __LINE__);
        abort();
    }
    DataTypeWithValue unit;
    unit.tag = DataTypeWithValue_Unit;
    if (create_known_variable_value(unit, &entry->data_type) != 0) {
        fprintf(stderr, "panicked: memory allocation failed: %s:%d\n", __FILE__,
                __LINE__);
        abort();
    }
    entry->indent = 0;
    hashtable_insert(self, entry);
}

static void prepopulate_builtin_functions(HashTable *self) {
    add_builtin_function(self, "print");
    add_builtin_function(self, "readInt");
    add_builtin_function(self, "readLine");
    add_builtin_function(self, "readDouble");
    add_builtin_function(self, "toStr");
    add_builtin_function(self, "toInt");
    add_builtin_function(self, "strLength");
    add_builtin_function(self, "subStr");
    add_builtin_function(self, "ord");
    add_builtin_function(self, "chr");
}

HashTable hashtable_new(void) {
    HashTable hashtable;
    hashtable.items = calloc(HASH_TABLE_SIZE, sizeof(HashtableEntry *));
    hashtable.length = 0;
    prepopulate_builtin_functions(&hashtable);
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

typedef enum {
    ToFind_LastMatchingElement,
    ToFind_FirstEmptySpace,
} ToFind;

static long hashtable_get_index(HashTable *self, char *key, ToFind to_find) {
    unsigned long long hash = hash_key(key);
    long index = (long)(hash % HASH_TABLE_SIZE);
    long last_matching_index = index;
    while (self->items[index] != NULL &&
           strcmp(self->items[index]->name, key) != 0) {
        index = (index + 1) % HASH_TABLE_SIZE;
    }

    switch (to_find) {
    case ToFind_LastMatchingElement:
        while (self->items[index] != NULL) {
            if (strcmp(self->items[index]->name, key) == 0) {
                last_matching_index = index;
            }
            index = (index + 1) % HASH_TABLE_SIZE;
        }
        break;
    case ToFind_FirstEmptySpace:
        while (self->items[index] != NULL) {
            index = (index + 1) % HASH_TABLE_SIZE;
        }
        break;
    }

    return (HASH_TABLE_SIZE + last_matching_index - 1) % HASH_TABLE_SIZE;
}

HashtableEntry *hashtable_get(HashTable *self, char *key, long *index) {
    long found_index =
        hashtable_get_index(self, key, ToFind_LastMatchingElement);
    *index = found_index;
    return self->items[found_index];
}

void hashtable_insert(HashTable *self, HashtableEntry *key) {
    char *name = key->name;
    size_t index =
        (size_t)hashtable_get_index(self, name, ToFind_FirstEmptySpace);

    // TODO: finish
    // I'm doing this the expensive way for now instead of in-place
    // Create a new hash table with a capacity twice as big and re-hash
    // everything

    if (self->items[index] != NULL) {
        free_hashtable_entry(self->items[index]);
    }
    self->items[index] = key;
    self->length += 1;
}

int hashtable_delete(HashTable *self, char *key) {
    long found_index;
    // NOTE: should we take ownership of the variable instead so that it cannot
    // be used to delete the same index again?
    HashtableEntry *variable = hashtable_get(self, key, &found_index);
    long index = found_index;
    if (variable == NULL) {
        return 0;
    }

    long target_index = index;
    long source_index;
    if (target_index < HASH_TABLE_SIZE - 1) {
        source_index = target_index + 1;
    } else {
        source_index = (HASH_TABLE_SIZE + target_index + 1) % HASH_TABLE_SIZE;
    }

    while (1) {
        long next_index =
            (HASH_TABLE_SIZE + source_index + 1) % HASH_TABLE_SIZE;
        HashtableEntry *next = self->items[next_index];
        self->items[next_index] = NULL;
        if (next == NULL) {
            break;
        }
        unsigned long long hash = hash_key(next->name);
        if (hash <= (unsigned long long)target_index) {
            if (target_index >= HASH_TABLE_SIZE) {
                fprintf(stderr,
                        "panicked: index out of bounds: the len is %d but the "
                        "index is %ld: %s:%d\n",
                        HASH_TABLE_SIZE, target_index, __FILE__, __LINE__);
                abort();
            }
            if (self->items[target_index] != NULL) {
                free_hashtable_entry(self->items[target_index]);
            }
            self->items[target_index] = next;
            target_index = source_index;
            source_index += 1;
        } else {
            free_hashtable_entry(next);
        }
    }
    self->length -= 1;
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
