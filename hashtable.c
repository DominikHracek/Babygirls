// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

#include "hashtable.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FNV_OFFSET_BASIS ((long)0xcbf29ce484222325ULL)
#define FNV_PRIME ((long)0x100000001b3ULL)
#define HASH_TABLE_SIZE (4096)

/** https://en.wikipedia.org/wiki/Fowler-Noll-Vo_hash_function */
typedef struct {
    long inner_state;
} TokenHasher;

static TokenHasher token_hasher_new(void) {
    TokenHasher hasher;
    hasher.inner_state = FNV_OFFSET_BASIS;
    return hasher;
}

static long token_hasher_finish(TokenHasher *self) { return self->inner_state; }

static void token_hasher_write(TokenHasher *self, unsigned char *bytes,
                               size_t length) {
    for (size_t i = 0; i < length; i++) {
        self->inner_state ^= (long)bytes[i];
        self->inner_state *= FNV_PRIME;
    }
}

static long hash_key(char *key) {
    TokenHasher hasher = token_hasher_new();
    token_hasher_write(&hasher, (unsigned char *)key, strlen(key));
    return token_hasher_finish(&hasher);
}

static void free_identifier(Identifier *identifier) {
    free(identifier->name);
    free(identifier);
}

HashTable hashtable_new(void) {
    HashTable hashtable;
    hashtable.items = malloc(HASH_TABLE_SIZE * sizeof(Identifier *));
    hashtable.length = 0;
    hashtable.capacity = HASH_TABLE_SIZE;
    return hashtable;
}

void hashtable_free(HashTable *self) {
    for (size_t i = 0; i < self->length; i++) {
        if (self->items[i] != NULL) {
            free_identifier(self->items[i]);
        }
    }
    free(self->items);
}

int hashtable_get(HashTable *self, char *key, long *index) {
    long hash = hash_key(key);
    long found_index = hash % HASH_TABLE_SIZE;
    while (found_index < self->length && self->items[found_index] != NULL &&
           strcmp(self->items[found_index]->name, key) != 0) {
        found_index = (found_index + 1) % HASH_TABLE_SIZE;
    }

    *index = found_index;
    if (found_index < self->length) {
        return 0;
    }
    return 1;
}

short *hashtable_get_indent(HashTable *self, char *key) {
    long found_index;
    hashtable_get(self, key, &found_index);
    size_t index = (size_t)found_index;

    if (index >= self->length) {
        fprintf(stderr,
                "panicked: index out of bounds: the len is %zu but the index "
                "is %zu: %s:%d\n",
                self->length, index, __FILE__, __LINE__);
        abort();
    }
    if (self->items[index] == NULL) {
        return NULL;
    }
    return &self->items[index]->indent;
}

int hashtable_insert(HashTable *self, char *key, short indent) {
    long found_index;
    hashtable_get(self, key, &found_index);
    size_t index = (size_t)found_index;

    if (index >= self->length) {
        fprintf(stderr,
                "panicked: index out of bounds: the len is %zu but the index "
                "is %zu: %s:%d\n",
                self->length, index, __FILE__, __LINE__);
        abort();
    }
    Identifier *identifier = malloc(sizeof(Identifier));
    if (identifier == NULL) {
        return 1;
    }
    identifier->name = strdup(key);
    if (identifier->name == NULL) {
        free(identifier);
        return 1;
    }
    identifier->indent = indent;
    if (self->items[index] != NULL) {
        free_identifier(self->items[index]);
    }
    self->items[index] = identifier;
    return 0;
}

int hashtable_delete(HashTable *self, char *key) {
    long found_index;
    hashtable_get(self, key, &found_index);
    size_t index = (size_t)found_index;

    while (1) {
        if (index + 1 >= self->length) {
            fprintf(stderr,
                    "panicked: index out of bounds: the len is %zu but the "
                    "index is %zu: %s:%d\n",
                    self->length, index + 1, __FILE__, __LINE__);
            abort();
        }
        Identifier *next = self->items[index + 1];
        self->items[index + 1] = NULL;
        if (next == NULL) {
            break;
        }
        if (self->items[index] != NULL) {
            free_identifier(self->items[index]);
        }
        self->items[index] = next;
        index += 1;
    }
    if (index >= self->length) {
        fprintf(stderr,
                "panicked: removal index (is %zu) should be < len (is %zu): "
                "%s:%d\n",
                index, self->length, __FILE__, __LINE__);
        abort();
    }
    if (self->items[index] != NULL) {
        free_identifier(self->items[index]);
    }
    for (size_t i = index; i + 1 < self->length; i++) {
        self->items[i] = self->items[i + 1];
    }
    self->length -= 1;
    return 0;
}
