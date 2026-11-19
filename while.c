/**
 * @file while.c
 * @brief Parser of while loops.
 */

#include "parser.h"
#include "scanner.h"
#include <stdlib.h>

/**
 * @brief Checks whether a token is the `do` keyword.
 *
 * @param token The token to check
 * @return Non-zero if the token is the `do` keyword
 */
static int is_do_token(Token *token) {
    return token->type == T_KEY_WORD && token->keyword == KW_do;
}

int parse_while(Parser *self, AstPart *ast_part) {
    ArithmeticPart condition;
    if (parse_arithmetics(self, NULL, OPEN_PAREN_PRECEDENCE, is_do_token,
                          &condition) != 0) {
        return 1;
    }
    short while_indent = self->indent;

    Token do_token;
    if (expect_keyword(self, KW_do, &do_token) != 0) {
        free_arithmetic_part(&condition);
        return 1;
    }
    free_token(&do_token);
    Ast body;
    if (parse_body(self, while_indent, &body) != 0) {
        free_arithmetic_part(&condition);
        return 1;
    }

    AstPart *new_condition = malloc(sizeof(AstPart));
    if (new_condition == NULL) {
        free_ast_vec(&body);
        free_arithmetic_part(&condition);
        return 1;
    }
    new_condition->tag = Arithmetic;
    new_condition->Arithmetic = condition;
    ast_part->tag = While;
    ast_part->While.condition = new_condition;
    ast_part->While.body = body;
    return 0;
}
