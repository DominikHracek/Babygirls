/**
 * @file symtable.h
 * @brief The symbol table with all variable and function names.
 *
 * The symtable is a stack of hashtables, one for every scope. The first one
 * holds the built-in and the user-defined functions and is never removed.
 */

#ifndef SYMTABLE_H
#define SYMTABLE_H

#include "parser.h"

/**
 * @brief What a Symbol describes.
 */
typedef enum {
    Symbol_Variable,          /**< A variable */
    Symbol_FunctionSignature, /**< A function signature */
    Symbol_FunctionCall,      /**< A function call */
} SymbolTag;

/**
 * @brief A symbol stored in the symtable.
 */
typedef struct {
    SymbolTag tag; /**< Which member of the union is in use */
    union {
        /** A variable */
        struct {
            int mut;                     /**< Non-zero for `var`, zero for `val` */
            char *name;                  /**< Name of the variable */
            VariableDataType *data_type; /**< Data type of the variable, or NULL */
            short indent;                /**< Indentation where it is defined */
        } Variable;

        /** A function signature */
        struct {
            int is_main;                     /**< Non-zero for `@main` */
            char *name;                      /**< Name of the function */
            FunctionSignatureArguments args; /**< Parameters of the function */
            DataType *return_type;           /**< Data type it returns, NULL if inferred */
        } FunctionSignature;

        /** A function call */
        struct {
            char *name;                      /**< Name of the called function */
            FunctionCallArguments arguments; /**< Arguments of the call */
        } FunctionCall;
    };
} Symbol;

/**
 * @brief Creates a new symtable and fills it with the built-in functions.
 *
 * @param self The new symtable, owned by the caller who has to free it with
 * symtable_free()
 * @return 0 on success, INTERNAL_ERROR if memory could not be allocated
 */
int symtable_new(Symtable **self);

/**
 * @brief Frees the symtable along with all the hashtables and symbols in it.
 *
 * @param self The symtable to free
 */
void symtable_free(Symtable *self);

/**
 * @brief Inserts a symbol into the current scope.
 *
 * @param self The symtable
 * @param symbol The symbol to insert. It is owned by the symtable afterwards,
 * and it is freed if it cannot be inserted.
 * @return 0 on success, REDEFINED_SEMANTICS if the name is already defined in
 * the current scope, INTERNAL_ERROR if memory could not be allocated
 */
int symtable_insert(Symtable *self, Symbol *symbol);

/**
 * @brief Looks a symbol up by its name.
 *
 * The scopes are searched from the current one to the first one.
 *
 * @param self The symtable
 * @param name The name of the symbol
 * @return The symbol, owned by the symtable, or NULL if there is none
 */
Symbol *symtable_get(Symtable *self, char *name);

/**
 *
 *@brief Looks a symbol up by its name but in the last scope
 *
 *
 * @param self The symtable
 * @param name The name of the symbol
 * @return The symbol, owned by the symtable, or NULL if there is none
 */
Symbol *symtable_get_local(Symtable *self, char *name);

/**
 * @brief Enters a new scope by creating a new hashtable.
 *
 * This is done when entering the body of an if, a while, a function, etc.
 *
 * @param self The symtable
 * @return 0 on success, INTERNAL_ERROR if memory could not be allocated
 */
int symtable_enter_scope(Symtable *self);

/**
 * @brief Leaves the current scope, freeing all symbols defined in it.
 *
 * The first scope, with the functions, is never left.
 *
 * @param self The symtable
 */
void symtable_leave_scope(Symtable *self);

/**
 * @brief Creates a symbol from a function signature.
 *
 * The symbol holds a copy of the signature, so the signature is not consumed.
 *
 * @param signature The signature to copy
 * @param symbol The new symbol, owned by the caller
 * @return 0 on success, INTERNAL_ERROR if memory could not be allocated
 */
int symbol_from_function_signature(FunctionSignature *signature, Symbol **symbol);

#endif
