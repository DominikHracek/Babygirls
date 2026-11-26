/**
 * @file hashtable.h
 * @author Dominik Hráček <xhraced00>
 * @brief Hashtabulka s otevřeným adresováním a lineárním probingem.
 */

#ifndef HASHTABLE_H
#define HASHTABLE_H

/** @brief Počet slotů v hashtabulce */
#define HASH_TABLE_SIZE (128)

/**
 * @brief Položka uložená v hashtabulce.
 */
typedef struct {
    char *name;             /**< Klíč položky */
    void *symbol_data_type; /**< Uložená hodnota */
} Item;

/**
 * @brief Hashtabulka s pevným počtem slotů.
 *
 * Prázdný slot je NULL.
 */
typedef struct {
    Item *items[HASH_TABLE_SIZE]; /**< Sloty */
} HashTable;

/**
 * @brief Inicializuje hashtabulku s všemi sloty nastavenými na prázdno.
 *
 * @param self Hashtabulka k inicializaci
 */
void hashtable_new(HashTable *self);

/**
 * @brief Uvolní všechny položky hashtabulky, včetně jejich klíčů
 * a hodnot.
 *
 * @param self Hashtabulka k uvolnění
 * @param free_value Funkce, která uvolní uloženou hodnotu
 */
void hashtable_free(HashTable *self, void (*free_value)(void *));

/**
 * @brief Vyhledá položku podle jejího klíče.
 *
 * @param self Hashtabulka
 * @param key Klíč položky
 * @return Položka nebo NULL, pokud neexistuje
 */
Item *hashtable_get(HashTable *self, char *key);

/**
 * @brief Vloží položku do hashtabulky.
 *
 * @param self Hashtabulka
 * @param key Položka k vložení
 * @return 0 při úspěchu, REDEFINED_SEMANTICS, pokud klíč již existuje,
 * INTERNAL_ERROR, pokud je hashtabulka plná
 */
int hashtable_insert(HashTable *self, Item *key);

#endif
