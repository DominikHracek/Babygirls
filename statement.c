// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

#include "hashtable.h"
#include "parser.h"
#include "scanner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int is_line_end(Token *token) { return token->type == T_LF; }

static int parse_left_side_statement(Parser *self, int mutability, char *name,
                                     ArithmeticPart *arithmetic_part) {
    DataType *data_type;
    if (read_data_type(self, &data_type) != 0) {
        return 1;
    }

    Token equal;
    if (expect_token(self, T_EQUALS, &equal) != 0) {
        free(data_type);
        return 1;
    }
    free_token(&equal);

    HashtableEntry *entry = malloc(sizeof(HashtableEntry));
    if (entry == NULL) {
        free(data_type);
        return 1;
    }
    entry->tag = HashtableEntry_Variable;
    entry->Variable.mut = mutability;
    entry->Variable.name = strdup(name);
    if (entry->Variable.name == NULL) {
        free(entry);
        free(data_type);
        return 1;
    }
    if (create_unknown_variable_value(data_type, &entry->Variable.data_type) !=
        0) {
        free(entry->Variable.name);
        free(entry);
        free(data_type);
        return 1;
    }
    entry->Variable.indent = self->indent;
    hashtable_insert(&self->hash_table, entry);

    arithmetic_part->tag = ArithmeticPart_Identifier;
    arithmetic_part->Identifier.name = strdup(name);
    if (arithmetic_part->Identifier.name == NULL) {
        free(data_type);
        return 1;
    }
    arithmetic_part->Identifier.data_type = data_type;
    return 0;
}

// TODO: actually implement this
// NOTE: can we just return an `AstPart`? Because Int(int) is already in AstPart
// so the ArithmeticPart can just become yet another variant of the `ArtPart`
// enum
int parse_statement(Parser *self, char *name, int *variable_mutability,
                    AstPart *ast_part) {
    DataType *data_type = NULL;
    if (variable_mutability != NULL) {
        ArithmeticPart left_side;
        if (parse_left_side_statement(self, *variable_mutability, name,
                                      &left_side) != 0) {
            return 1;
        }
        free(left_side.Identifier.name);
        data_type = left_side.Identifier.data_type;
    } else {
        Token *peeked;
        int peek_status = peek_token(self, &peeked);
        if (peek_status == 0 && peeked->type == T_EOF) {
            fprintf(stderr, "TODO: EOF after an identifier\n");
            return 1;
        }
        if (peek_status == 0 && peeked->type == T_EQUALS) {
            Token equal_sign;
            next_token(self, &equal_sign);
            free_token(&equal_sign);
        } else {
            ArithmeticPart right_side;
            if (parse_arithmetics(self, name, OPEN_PAREN_PRECEDENCE,
                                  is_line_end, &right_side) != 0) {
                return 1;
            }
            ast_part->tag = Statement;
            ast_part->Statement.left_side = NULL;
            ast_part->Statement.right_side = right_side;
            return 0;
        }
    }

    long hashed_index;
    HashtableEntry *found =
        hashtable_get(&self->hash_table, name, &hashed_index);
    if (found == NULL) {
        free(data_type);
        return 1;
    }
    if (found->tag != HashtableEntry_Variable) {
        fprintf(stderr, "expected a variable\n");
        free(data_type);
        return 1;
    }
    int mutable_entry = found->Variable.mut;

    HashtableEntry *left_side = malloc(sizeof(HashtableEntry));
    if (left_side == NULL) {
        free(data_type);
        return 1;
    }
    left_side->tag = HashtableEntry_Variable;
    left_side->Variable.mut = mutable_entry;
    left_side->Variable.name = strdup(name);
    if (left_side->Variable.name == NULL) {
        free(left_side);
        free(data_type);
        return 1;
    }
    int unknown_status = create_unknown_variable_value(
        data_type, &left_side->Variable.data_type);
    free(data_type);
    if (unknown_status != 0) {
        free(left_side->Variable.name);
        free(left_side);
        return 1;
    }
    left_side->Variable.indent = self->indent;
    ArithmeticPart right_side;
    if (parse_arithmetics(self, NULL, OPEN_PAREN_PRECEDENCE, is_line_end,
                          &right_side) != 0) {
        free_hashtable_entry(left_side);
        return 1;
    }

    ast_part->tag = Statement;
    ast_part->Statement.left_side = left_side;
    ast_part->Statement.right_side = right_side;
    return 0;
}
