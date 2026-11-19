/**
 * @file hashtable.c
 * @author Dominik Hráček <xhraced00>
 * @brief Implementace hashtable
 */

#include "errors.h"
#include "hashtable.h"
#include <stdlib.h>
#include <string.h>

/**
 * @brief Počáteční stav hashovací funkce.
 *
 * @see https://en.wikipedia.org/wiki/Fowler-Noll-Vo_hash_function
 */
#define FNV_OFFSET_BASIS ((unsigned long long)0xcbf29ce484222325ULL)

/**
 * @brief Prvočíslo, kterým se stav násobí pro každý byte.
 *
 * @see https://en.wikipedia.org/wiki/Fowler-Noll-Vo_hash_function
 */
#define FNV_PRIME ((unsigned long long)0x100000001b3ULL)

/**
 * @brief Stav hashovací funkce FNV-1a.
 *
 * @see https://en.wikipedia.org/wiki/Fowler-Noll-Vo_hash_function
 */
typedef struct {
    unsigned long long inner_state; /**< Hash doposud zapsaných bajtů */
} TokenHasher;

/**
 * @brief Vytvoří hashovací funkci v jejím počátečním stavu.
 *
 * @return Nová hashovací funkce
 */
static TokenHasher token_hasher_new(void) {
    TokenHasher hasher;
    hasher.inner_state = FNV_OFFSET_BASIS;
    return hasher;
}

/**
 * @brief Získá hash všech dosud zapsaných bytů.
 *
 * @param self Hashovací funkce
 * @return Hash
 */
static unsigned long long token_hasher_finish(TokenHasher *self) {
    return self->inner_state;
}

/**
 * @brief Zapíše bajty do hashovací funkce.
 *
 * @param self Hashovací funkce
 * @param bytes Bajty k hashnutí
 * @param length Počet bajtů
 */
static void token_hasher_write(TokenHasher *self, unsigned char *bytes,
                               size_t length) {
    for (size_t i = 0; i < length; i++) {
        self->inner_state ^= (unsigned long long)bytes[i];
        self->inner_state *= FNV_PRIME;
    }
}

/**
 * @brief To, co hashtable_get_index() hledá.
 */
typedef enum {
    ToFind_LastMatchingElement, /**< Poslední položka s daným klíčem */
    ToFind_FirstEmptySpace,     /**< První volné místo pro daný klíč */
} ToFind;
void hashtable_new(HashTable *self) {
    for (long i = 0; i < HASH_TABLE_SIZE; i++) {
        self->items[i] = NULL;
    }
}

void hashtable_free(HashTable *self, void (*free_value)(void *)) {
    for (long i = 0; i < HASH_TABLE_SIZE; i++) {
        if (self->items[i] != NULL) {
            free(self->items[i]->name);
            free_value(self->items[i]->symbol_data_type);
            free(self->items[i]);
        }
    }
}

/**
 * @brief Získá slot, na který se klíč hashuje.
 *
 * @param key Klíč
 * @return Index slotu, mezi 0 a HASH_TABLE_SIZE - 1
 */
static long get_hash(char *key) {
    TokenHasher hasher = token_hasher_new();
    token_hasher_write(&hasher, (unsigned char *)key, strlen(key));
    return (long)(token_hasher_finish(&hasher) % HASH_TABLE_SIZE);
}

/**
 * @brief Najde index slotu pro klíč pomocí lineárního probingu.
 *
 * @param self Hashtabulka
 * @param key Klíč
 * @param to_find Zda najít poslední položku s klíčem, nebo první volný
 * slot, kde lze uložit položku s klíčem
 * @return Index slotu, nebo -1, pokud žádný neexistuje
 */
static long hashtable_get_index(HashTable *self, char *key, ToFind to_find) {
    long hash = get_hash(key);
    long index_to_return = hash;
    while (self->items[index_to_return] != NULL &&
           strcmp(self->items[index_to_return]->name, key) != 0) {
        if (index_to_return < HASH_TABLE_SIZE - 1) {
            index_to_return += 1;
        } else {
            index_to_return = 0;
        }

        if (index_to_return == hash) {
            return -1;
        }
    }
    long last_matching_index = index_to_return;

    switch (to_find) {
    case ToFind_LastMatchingElement:
        while (self->items[index_to_return] != NULL) {
            if (strcmp(self->items[index_to_return]->name, key) == 0) {
                last_matching_index = index_to_return;
            }
            if (index_to_return < HASH_TABLE_SIZE - 1) {
                index_to_return += 1;
            } else {
                index_to_return = 0;
            }

            if (index_to_return == hash) {
                return last_matching_index;
            }
        }
        break;
    case ToFind_FirstEmptySpace:
        while (self->items[index_to_return] != NULL) {
            if (index_to_return < HASH_TABLE_SIZE - 1) {
                index_to_return += 1;
            } else {
                index_to_return = 0;
            }

            if (index_to_return == hash) {
                return -1;
            }
        }
        last_matching_index = index_to_return;
        break;
    }
    return last_matching_index;
}

Item *hashtable_get(HashTable *self, char *key) {
    long index = hashtable_get_index(self, key, ToFind_LastMatchingElement);
    if (index == -1) {
        return NULL;
    }
    return self->items[index];
}

int hashtable_insert(HashTable *self, Item *key) {
    char *name = key->name;

    if (hashtable_get(self, name) != NULL) {
        return REDEFINED_SEMANTICS;
    }

    long index = hashtable_get_index(self, name, ToFind_FirstEmptySpace);
    if (index == -1) {
        return INTERNAL_ERROR;
    }

    self->items[index] = key;
    return 0;
}
