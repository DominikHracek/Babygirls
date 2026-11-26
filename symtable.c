// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

/**
 * @file symtable.c
 * @brief Implementation of the symtable.
 */

#include "symtable.h"
#include "errors.h"
#include "hashtable.h"
#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief The symtable, a dynamic array of hashtables, one for every scope.
 *
 * A new scope is entered with a function, an if, a while, etc. and its
 * hashtable is freed when the scope is left.
 */
struct Symtable {
    HashTable *scopes; /**< The hashtables, the first one is the global scope */
    long length;       /**< Number of scopes in use */
    long capacity;     /**< Number of scopes that fit */
};

/**
 * @brief Gets the name of a symbol.
 *
 * @param self The symbol
 * @return The name, owned by the symbol
 */
static char *get_name(Symbol *self) {
    switch (self->tag) {
    case Symbol_Variable:
        return self->Variable.name;
    case Symbol_FunctionSignature:
        return self->FunctionSignature.name;
    case Symbol_FunctionCall:
        return self->FunctionCall.name;
    }
    return NULL;
}

/**
 * @brief Frees a symbol and everything it owns.
 *
 * It is used as the function that frees the values of a hashtable.
 *
 * @param value The Symbol to free
 */
static void free_symbol(void *value) {
    Symbol *symbol = value;
    switch (symbol->tag) {
    case Symbol_Variable:
        free(symbol->Variable.name);
        if (symbol->Variable.data_type != NULL) {
            free_variable_data_type(symbol->Variable.data_type);
        }
        break;
    case Symbol_FunctionSignature:
        free(symbol->FunctionSignature.name);
        free_function_signature_arguments(&symbol->FunctionSignature.args);
        free(symbol->FunctionSignature.return_type);
        break;
    case Symbol_FunctionCall:
        free(symbol->FunctionCall.name);
        free_function_call_arguments(&symbol->FunctionCall.arguments);
        break;
    }
    free(symbol);
}

int symbol_from_function_signature(FunctionSignature *signature, Symbol **symbol) {
    *symbol = malloc(sizeof(Symbol));
    if (*symbol == NULL) {
        return INTERNAL_ERROR;
    }
    (*symbol)->tag = Symbol_FunctionSignature;
    (*symbol)->FunctionSignature.is_main = signature->is_main;
    (*symbol)->FunctionSignature.name = strdup(signature->name);
    if ((*symbol)->FunctionSignature.name == NULL) {
        free(*symbol);
        *symbol = NULL;
        return INTERNAL_ERROR;
    }
    if (copy_function_signature_arguments(&signature->args, &(*symbol)->FunctionSignature.args) !=
        0) {
        free((*symbol)->FunctionSignature.name);
        free(*symbol);
        *symbol = NULL;
        return INTERNAL_ERROR;
    }
    (*symbol)->FunctionSignature.return_type = NULL;
    if (signature->return_type != NULL) {
        (*symbol)->FunctionSignature.return_type = malloc(sizeof(DataType));
        if ((*symbol)->FunctionSignature.return_type == NULL) {
            free((*symbol)->FunctionSignature.name);
            free_function_signature_arguments(&(*symbol)->FunctionSignature.args);
            free(*symbol);
            *symbol = NULL;
            return INTERNAL_ERROR;
        }
        *(*symbol)->FunctionSignature.return_type = *signature->return_type;
    }
    return 0;
}

/**
 * @brief Inserts a symbol into a hashtable.
 *
 * @param hashtable The hashtable to insert into
 * @param symbol The symbol to insert, owned by the hashtable on success and
 * freed on failure
 * @return 0 on success, REDEFINED_SEMANTICS if the name already exists,
 * INTERNAL_ERROR if memory could not be allocated
 */
static int insert_symbol(HashTable *hashtable, Symbol *symbol) {
    int status;
    Item *item = malloc(sizeof(Item));
    if (item == NULL) {
        fprintf(stderr, "out of memory\n");
        free_symbol(symbol);
        return INTERNAL_ERROR;
    }
    item->name = strdup(get_name(symbol));
    if (item->name == NULL) {
        fprintf(stderr, "out of memory\n");
        free(item);
        free_symbol(symbol);
        return INTERNAL_ERROR;
    }
    item->symbol_data_type = symbol;

    status = hashtable_insert(hashtable, item);
    if (status != 0) {
        free(item->name);
        free(item);
        free_symbol(symbol);
        return status;
    }
    return 0;
}

/**
 * @brief Creates a language built-in function and inserts it into a hashtable.
 *
 * @param self The hashtable to insert into
 * @param name Name of the function
 * @param arguments Data types of the parameters of the function
 * @param arguments_length Number of the parameters
 * @param return_type Data type the function returns
 * @return 0 on success, REDEFINED_SEMANTICS or INTERNAL_ERROR on error
 */
static int create_builtin_function(HashTable *self, char *name, DataType *arguments,
                                   int arguments_length, DataType return_type) {
    Symbol *symbol = malloc(sizeof(Symbol));
    if (symbol == NULL) {
        fprintf(stderr, "out of memory\n");
        return INTERNAL_ERROR;
    }

    // each built-in function is marked as not main and their parameters and
    // return types are specified in the arguments
    symbol->tag = Symbol_FunctionSignature;
    symbol->FunctionSignature.is_main = 0;
    symbol->FunctionSignature.args.items = NULL;
    symbol->FunctionSignature.args.length = 0;
    symbol->FunctionSignature.args.capacity = 0;
    symbol->FunctionSignature.return_type = NULL;
    symbol->FunctionSignature.name = strdup(name);
    if (symbol->FunctionSignature.name == NULL) {
        fprintf(stderr, "out of memory\n");
        free_symbol(symbol);
        return INTERNAL_ERROR;
    }
    symbol->FunctionSignature.return_type = malloc(sizeof(DataType));
    if (symbol->FunctionSignature.return_type == NULL) {
        fprintf(stderr, "out of memory\n");
        free_symbol(symbol);
        return INTERNAL_ERROR;
    }
    *symbol->FunctionSignature.return_type = return_type;

    // create a vector with all the arguments with their data types set.
    // note that the name is not important here as we only care about the data
    // type for the future type checking
    for (int i = 0; i < arguments_length; i++) {
        FunctionSignatureArgument argument;
        argument.name = NULL;
        argument.data_type = malloc(sizeof(DataType));
        if (argument.data_type == NULL) {
            fprintf(stderr, "out of memory\n");
            free_symbol(symbol);
            return INTERNAL_ERROR;
        }
        *argument.data_type = arguments[i];
        if (function_signature_arguments_push(&symbol->FunctionSignature.args, argument) != 0) {
            fprintf(stderr, "out of memory\n");
            free(argument.data_type);
            free_symbol(symbol);
            return INTERNAL_ERROR;
        }
    }
    return insert_symbol(self, symbol);
}

/**
 * @brief Creates all language built-in functions.
 *
 * These are print, readInt, readLine, readDouble, readBoolean, toStr,
 * toInt, strLength, subStr, ord and chr.
 *
 * @param functions The hashtable to insert into
 * @return 0 on success, REDEFINED_SEMANTICS or INTERNAL_ERROR on error
 */
static int prepopulate_builtin_functions(HashTable *functions) {
    int status;
    DataType print_arguments[] = {DataType_Any};
    status = create_builtin_function(functions, "print", print_arguments, 1, DataType_Unit);
    if (status != 0) {
        return status;
    }
    status = create_builtin_function(functions, "readInt", NULL, 0, DataType_Int);
    if (status != 0) {
        return status;
    }
    status = create_builtin_function(functions, "readLine", NULL, 0, DataType_String);
    if (status != 0) {
        return status;
    }
    status = create_builtin_function(functions, "readDouble", NULL, 0, DataType_Double);
    if (status != 0) {
        return status;
    }
    status = create_builtin_function(functions, "readBoolean", NULL, 0, DataType_Boolean);
    if (status != 0) {
        return status;
    }
    DataType to_str_arguments[] = {DataType_Any};
    status = create_builtin_function(functions, "toStr", to_str_arguments, 1, DataType_String);
    if (status != 0) {
        return status;
    }
    DataType to_int_arguments[] = {DataType_Double};
    status = create_builtin_function(functions, "toInt", to_int_arguments, 1, DataType_Int);
    if (status != 0) {
        return status;
    }
    DataType str_length_arguments[] = {DataType_String};
    status = create_builtin_function(functions, "strLength", str_length_arguments, 1, DataType_Int);
    if (status != 0) {
        return status;
    }
    DataType sub_str_arguments[] = {DataType_String, DataType_Int, DataType_Int};
    status = create_builtin_function(functions, "subStr", sub_str_arguments, 3, DataType_String);
    if (status != 0) {
        return status;
    }
    DataType ord_arguments[] = {DataType_String, DataType_Int};
    status = create_builtin_function(functions, "ord", ord_arguments, 2, DataType_Int);
    if (status != 0) {
        return status;
    }
    DataType chr_arguments[] = {DataType_Int};
    status = create_builtin_function(functions, "chr", chr_arguments, 1, DataType_String);
    if (status != 0) {
        return status;
    }
    return 0;
}

int symtable_new(Symtable **self) {
    int status;
    *self = malloc(sizeof(Symtable));
    if (*self == NULL) {
        fprintf(stderr, "out of memory\n");
        return INTERNAL_ERROR;
    }
    (*self)->scopes = malloc(sizeof(HashTable) * 8);
    if ((*self)->scopes == NULL) {
        fprintf(stderr, "out of memory\n");
        free(*self);
        *self = NULL;
        return INTERNAL_ERROR;
    }
    (*self)->length = 1;
    (*self)->capacity = 8;
    hashtable_new(&(*self)->scopes[0]);
    status = prepopulate_builtin_functions(&(*self)->scopes[0]);
    if (status != 0) {
        symtable_free(*self);
        *self = NULL;
        return status;
    }
    return 0;
}

void symtable_free(Symtable *self) {
    for (long i = 0; i < self->length; i++) {
        hashtable_free(&self->scopes[i], free_symbol);
    }
    free(self->scopes);
    free(self);
}

int symtable_insert(Symtable *self, Symbol *symbol) {
    // there is always at least one hashtable for identifiers because
    // symtable_leave_scope doesn't pop the last hashtable
    HashTable *hashtable = &self->scopes[self->length - 1];

    return insert_symbol(hashtable, symbol);
}

Symbol *symtable_get(Symtable *self, char *name) {
    for (long i = self->length - 1; i >= 0; i--) {
        Item *item = hashtable_get(&self->scopes[i], name);
        if (item != NULL) {
            return item->symbol_data_type;
        }
    }
    return NULL;
}

int symtable_enter_scope(Symtable *self) {
    if (self->length >= self->capacity) {
        long new_capacity = self->capacity * 2;
        HashTable *new_scopes = realloc(self->scopes, (size_t)new_capacity * sizeof(HashTable));
        if (new_scopes == NULL) {
            fprintf(stderr, "out of memory\n");
            return INTERNAL_ERROR;
        }
        self->scopes = new_scopes;
        self->capacity = new_capacity;
    }
    hashtable_new(&self->scopes[self->length]);
    self->length += 1;
    return 0;
}

void symtable_leave_scope(Symtable *self) {
    if (self->length != 1) {
        self->length -= 1;
        hashtable_free(&self->scopes[self->length], free_symbol);
    }
}

Symbol *symtable_get_local(Symtable *self, char *name) {
    Item *item = hashtable_get(&self->scopes[self->length - 1], name);

    if (item == NULL) {
        return NULL;
    }

    return item->symbol_data_type;
}
