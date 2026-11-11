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

static char *get_name(HashtableEntry *self) {
    switch (self->tag) {
    case HashtableEntry_Variable:
        return self->Variable.name;
    case HashtableEntry_FunctionSignature:
        return self->FunctionSignature.name;
    case HashtableEntry_FunctionCall:
        return self->FunctionCall.name;
    }
}

int clone_hashtable_entry(HashtableEntry *entry, HashtableEntry **copy) {
    *copy = malloc(sizeof(HashtableEntry));
    if (*copy == NULL) {
        return 1;
    }
    (*copy)->tag = entry->tag;
    switch (entry->tag) {
    case HashtableEntry_Variable:
        (*copy)->Variable.mut = entry->Variable.mut;
        (*copy)->Variable.name = strdup(entry->Variable.name);
        if ((*copy)->Variable.name == NULL) {
            free(*copy);
            *copy = NULL;
            return 1;
        }
        if (copy_variable_value(entry->Variable.data_type,
                                &(*copy)->Variable.data_type) != 0) {
            free((*copy)->Variable.name);
            free(*copy);
            *copy = NULL;
            return 1;
        }
        (*copy)->Variable.indent = entry->Variable.indent;
        break;
    case HashtableEntry_FunctionSignature:
        (*copy)->FunctionSignature.name = strdup(entry->FunctionSignature.name);
        if ((*copy)->FunctionSignature.name == NULL) {
            free(*copy);
            *copy = NULL;
            return 1;
        }
        if (copy_function_arguments(&entry->FunctionSignature.arguments,
                                    &(*copy)->FunctionSignature.arguments) !=
            0) {
            free((*copy)->FunctionSignature.name);
            free(*copy);
            *copy = NULL;
            return 1;
        }
        (*copy)->FunctionSignature.return_type =
            entry->FunctionSignature.return_type;
        (*copy)->FunctionSignature.indent = entry->FunctionSignature.indent;
        break;
    case HashtableEntry_FunctionCall:
        (*copy)->FunctionCall.name = strdup(entry->FunctionCall.name);
        if ((*copy)->FunctionCall.name == NULL) {
            free(*copy);
            *copy = NULL;
            return 1;
        }
        if (copy_function_arguments(&entry->FunctionCall.arguments,
                                    &(*copy)->FunctionCall.arguments) != 0) {
            free((*copy)->FunctionCall.name);
            free(*copy);
            *copy = NULL;
            return 1;
        }
        break;
    }
    return 0;
}

void free_hashtable_entry(HashtableEntry *entry) {
    switch (entry->tag) {
    case HashtableEntry_Variable:
        free(entry->Variable.name);
        if (entry->Variable.data_type != NULL) {
            free_variable_value(entry->Variable.data_type);
        }
        break;
    case HashtableEntry_FunctionSignature:
        free(entry->FunctionSignature.name);
        free_function_arguments(&entry->FunctionSignature.arguments);
        break;
    case HashtableEntry_FunctionCall:
        free(entry->FunctionCall.name);
        free_function_arguments(&entry->FunctionCall.arguments);
        break;
    }
    free(entry);
}

static int add_builtin_function(HashTable *self, char *name,
                                DataType *arguments, int arguments_length,
                                DataType return_type) {
    HashtableEntry *entry = malloc(sizeof(HashtableEntry));
    if (entry == NULL) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }
    entry->tag = HashtableEntry_FunctionSignature;
    entry->FunctionSignature.arguments.items = NULL;
    entry->FunctionSignature.arguments.length = 0;
    entry->FunctionSignature.arguments.capacity = 0;
    entry->FunctionSignature.name = strdup(name);
    if (entry->FunctionSignature.name == NULL) {
        fprintf(stderr, "out of memory\n");
        free_hashtable_entry(entry);
        return 1;
    }
    for (int i = 0; i < arguments_length; i++) {
        FunctionArgument argument;
        argument.name = NULL;
        if (create_unknown_variable_value(&arguments[i], &argument.data_type) !=
            0) {
            fprintf(stderr, "out of memory\n");
            free_hashtable_entry(entry);
            return 1;
        }
        if (function_arguments_push(&entry->FunctionSignature.arguments,
                                    argument) != 0) {
            fprintf(stderr, "out of memory\n");
            free_variable_value(argument.data_type);
            free_hashtable_entry(entry);
            return 1;
        }
    }
    entry->FunctionSignature.return_type = return_type;
    entry->FunctionSignature.indent = 0;
    hashtable_insert(self, entry);
    return 0;
}

static int prepopulate_builtin_functions(HashTable *self) {
    DataType print_arguments[] = {DataType_Any};
    if (add_builtin_function(self, "print", print_arguments, 1,
                             DataType_Unit) != 0) {
        return 1;
    }
    if (add_builtin_function(self, "readInt", NULL, 0, DataType_Int) != 0) {
        return 1;
    }
    if (add_builtin_function(self, "readLine", NULL, 0, DataType_String) != 0) {
        return 1;
    }
    if (add_builtin_function(self, "readDouble", NULL, 0, DataType_Double) !=
        0) {
        return 1;
    }
    DataType to_str_arguments[] = {DataType_Any};
    if (add_builtin_function(self, "toStr", to_str_arguments, 1,
                             DataType_String) != 0) {
        return 1;
    }
    DataType to_int_arguments[] = {DataType_Double};
    if (add_builtin_function(self, "toInt", to_int_arguments, 1,
                             DataType_Int) != 0) {
        return 1;
    }
    DataType str_length_arguments[] = {DataType_String};
    if (add_builtin_function(self, "strLength", str_length_arguments, 1,
                             DataType_Int) != 0) {
        return 1;
    }
    DataType sub_str_arguments[] = {DataType_String, DataType_Int,
                                    DataType_Int};
    if (add_builtin_function(self, "subStr", sub_str_arguments, 3,
                             DataType_String) != 0) {
        return 1;
    }
    DataType ord_arguments[] = {DataType_String, DataType_Int};
    if (add_builtin_function(self, "ord", ord_arguments, 2, DataType_Int) !=
        0) {
        return 1;
    }
    DataType chr_arguments[] = {DataType_Int};
    if (add_builtin_function(self, "chr", chr_arguments, 1, DataType_String) !=
        0) {
        return 1;
    }
    return 0;
}

int hashtable_new(HashTable *self) {
    self->items = calloc(HASH_TABLE_SIZE, sizeof(HashtableEntry *));
    self->length = 0;
    if (prepopulate_builtin_functions(self) != 0) {
        hashtable_free(self);
        return 1;
    }
    return 0;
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
           strcmp(get_name(self->items[index]), key) != 0) {
        index = (index + 1) % HASH_TABLE_SIZE;
    }

    switch (to_find) {
    case ToFind_LastMatchingElement:
        while (self->items[index] != NULL) {
            if (strcmp(get_name(self->items[index]), key) == 0) {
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
    char *name = get_name(key);
    size_t index =
        (size_t)hashtable_get_index(self, name, ToFind_FirstEmptySpace);

    // TODO: finish
    // I'm doing this the expensive way for now instead of in-place
    // if self.length == self.items.len() {
    //     let new_hash_table = Vec::with_capacity(self.length * 2).fill(None);
    // }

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
        unsigned long long hash = hash_key(get_name(next));
        if (hash <= (unsigned long long)target_index) {
            if (target_index >= HASH_TABLE_SIZE) {
                fprintf(stderr, "index out of bounds\n");
                return 1;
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
