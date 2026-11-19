/**
 * @file hashtable.h
 * @brief An open-addressing hashtable with linear probing.
 */

#ifndef HASHTABLE_H
#define HASHTABLE_H

/** @brief Number of slots in a hashtable */
#define HASH_TABLE_SIZE (128)

/**
 * @brief An item stored in a hashtable.
 */
typedef struct {
    char *name;             /**< Key of the item, owned by the item */
    void *symbol_data_type; /**< Stored value, owned by the item */
} Item;

/**
 * @brief A hashtable with a fixed number of slots.
 *
 * An empty slot is NULL.
 */
// TODO: change it to be heap allocated and fix moving elements when stretching
// the size of the array
typedef struct {
    Item *items[HASH_TABLE_SIZE]; /**< The slots */
} HashTable;

/**
 * @brief Initializes a hashtable with all slots empty.
 *
 * @param self The hashtable to initialize
 */
void hashtable_new(HashTable *self);

/**
 * @brief Frees all items of a hashtable, along with their keys and values.
 *
 * @param self The hashtable to free, the struct itself is not freed
 * @param free_value Function that frees a stored value
 */
void hashtable_free(HashTable *self, void (*free_value)(void *));

/**
 * @brief Looks an item up by its key.
 *
 * @param self The hashtable
 * @param key The key of the item
 * @return The item, owned by the hashtable, or NULL if there is none
 */
Item *hashtable_get(HashTable *self, char *key);

/**
 * @brief Inserts an item into a hashtable.
 *
 * @param self The hashtable
 * @param key The item to insert, owned by the hashtable on success
 * @return 0 on success, REDEFINED_SEMANTICS if the key already exists,
 * INTERNAL_ERROR if the hashtable is full
 */
int hashtable_insert(HashTable *self, Item *key);

#endif
