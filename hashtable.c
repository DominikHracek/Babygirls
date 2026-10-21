#include "hashtable.h"
#include "parser.h"
#include "scanner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FNV_OFFSET_BASIS ((long)0xcbf29ce484222325ULL)
#define FNV_PRIME ((long)0x100000001b3ULL)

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

static int token_hash(Token *key, TokenHasher *state) {
    char *string;
    if (token_to_string(key, &string) != 0) {
        return 1;
    }
    token_hasher_write(state, (unsigned char *)string, strlen(string));
    free(string);
    return 0;
}

HashTable hashtable_new(void) {
    HashTable hashtable;
    hashtable.items = NULL;
    hashtable.length = 0;
    hashtable.possible_states = 0;
    return hashtable;
}

void hashtable_free(HashTable *self) {
    for (size_t i = 0; i < self->length; i++) {
        if (self->items[i] != NULL) {
            free_token(self->items[i]);
            free(self->items[i]);
        }
    }
    free(self->items);
}

int hashtable_get(HashTable *self, Token *key, long *index) {
    TokenHasher hasher = token_hasher_new();
    if (token_hash(key, &hasher) != 0) {
        return 1;
    }
    long hash = token_hasher_finish(&hasher);
    if (self->possible_states == 0) {
        fprintf(stderr,
                "panicked: attempt to calculate the remainder with a divisor "
                "of zero: %s:%d\n",
                __FILE__, __LINE__);
        abort();
    }
    long found_index = hash % self->possible_states;
    while (found_index < self->length && self->items[found_index] != NULL &&
           !(token_equals(self->items[found_index], key))) {
        found_index = (found_index + 1) % self->possible_states;
    }
    *index = found_index;
    return 0;
}

int hashtable_insert(HashTable *self, Token key) {
    long index;
    if (hashtable_get(self, &key, &index) != 0) {
        return 1;
    }
    if (index >= self->length) {
        fprintf(stderr,
                "panicked: index out of bounds: the len is %zu but the index "
                "is %llu: %s:%d\n",
                self->length, (unsigned long long)index, __FILE__, __LINE__);
        abort();
    }
    Token *entry = malloc(sizeof(Token));
    if (entry == NULL) {
        return 1;
    }
    *entry = key;
    if (self->items[index] != NULL) {
        free_token(self->items[index]);
        free(self->items[index]);
    }
    self->items[index] = entry;
    return 0;
}

int hashtable_delete(HashTable *self, Token *key) {
    long found_index;
    if (hashtable_get(self, key, &found_index) != 0) {
        return 1;
    }
    size_t index = (size_t)found_index;
    while (1) {
        if (index + 1 >= self->length) {
            fprintf(stderr,
                    "panicked: index out of bounds: the len is %zu but the "
                    "index is %zu: %s:%d\n",
                    self->length, index + 1, __FILE__, __LINE__);
            abort();
        }
        Token *next = self->items[index + 1];
        self->items[index + 1] = NULL;
        if (next == NULL) {
            break;
        }
        if (self->items[index] != NULL) {
            free_token(self->items[index]);
            free(self->items[index]);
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
        free_token(self->items[index]);
        free(self->items[index]);
    }
    for (size_t i = index; i + 1 < self->length; i++) {
        self->items[i] = self->items[i + 1];
    }
    self->length -= 1;
    return 0;
}
