// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

#include "debug.h"
#include "hashtable.h"
#include "parser.h"
#include "scanner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int parse_identifier(Parser *self, Token *next, char *name, DataType *data_type,
                     AstPart *ast_part) {
    Token *peeked;
    if (peek_token(self, &peeked) == 0 &&
        (peeked->type == T_EQUALS || peeked->type == T_LEFT_PAREN)) {
        if (peeked->type == T_EQUALS) {
            Token equal;
            next_token(self, &equal);
            free_token(&equal);
        }

        ArithmeticPart identifier;
        if (parse_statement(self, next, data_type, &identifier) != 0) {
            return 1;
        }

        // although this is semantic analysis' job, I'm checking for validity
        // of the variable name regardless, cuz why not :)
        long hashed_index;
        HashtableEntry *hashed_entry =
            hashtable_get(&self->hash_table, name, &hashed_index);
        if (hashed_entry == NULL) {
            free_arithmetic_part(&identifier);
            return 1;
        }
        HashtableEntry *left_side;
        if (clone_hashtable_entry(hashed_entry, &left_side) != 0) {
            free_arithmetic_part(&identifier);
            return 1;
        }
        ast_part->tag = Statement;
        ast_part->Statement.left_side = left_side;
        ast_part->Statement.right_side = identifier;
        return 0;
    } else if (peek_token(self, &peeked) == 0 && peeked->type == T_LF) {
        char *identifier_name = strdup(name);
        if (identifier_name == NULL) {
            return 1;
        }
        DataType *copied_data_type;
        if (copy_data_type(data_type, &copied_data_type) != 0) {
            free(identifier_name);
            return 1;
        }
        // INFO: return type of a function, maybe change to an actual
        // ReturnType AstPart enum variant?
        ast_part->tag = Statement;
        ast_part->Statement.left_side = NULL;
        ast_part->Statement.right_side.tag = ArithmeticPart_Identifier;
        ast_part->Statement.right_side.Identifier.name = identifier_name;
        ast_part->Statement.right_side.Identifier.data_type = copied_data_type;
        return 0;
    } else {
        // TODO: also possible that it's just a simple inline function like
        //  def fn(x: Int, y: Int) -> Int {
        //      x + y
        //  }
        //  or even just
        //  def fn(x: Int) -> Int {
        //      x
        //  }
        // BUG: this is most probably incorrect as this is not a function
        // definition, but a function call, and will therefore most probably
        // fail
        // BUG: REMOVE THIS AS SOON AS IT'S FUNCTIONAL
        fprintf(stderr, "internal error: entered unreachable code: %s:%d\n",
                __FILE__, __LINE__);
        abort();
        if (parse_function(self, 0, ast_part) != 0) {
            return 1;
        }
        DBG(ast_part);
        return 0;
    }
}
