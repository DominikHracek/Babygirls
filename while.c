/**
 * @file while.c
 * @brief Parser of while loops.
 */

#include "errors.h"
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
    int status;
    ArithmeticPart condition;
    status = parse_arithmetics(self, NULL, is_do_token, &condition);
    if (status != 0) {
        return status;
    }
    short while_indent = self->indent;

    Token do_token;
    status = expect_keyword(self, KW_do, &do_token);
    if (status != 0) {
        free_arithmetic_part(&condition);
        return status;
    }
    free_token(&do_token);
    Token line_feed;
    status = expect_token(self, T_LF, &line_feed);
    if (status != 0) {
        free_arithmetic_part(&condition);
        return status;
    }
    free_token(&line_feed);
    Token indent_token;
    status = expect_token(self, T_INDENT, &indent_token);
    if (status != 0) {
        free_arithmetic_part(&condition);
        return status;
    }
    free_token(&indent_token);
    self->indent += 1;
    Ast body;
    status = parse_body(self, while_indent, &body);
    if (status != 0) {
        free_arithmetic_part(&condition);
        return status;
    }

    AstPart *new_condition = malloc(sizeof(AstPart));
    if (new_condition == NULL) {
        free_ast_vec(&body);
        free_arithmetic_part(&condition);
        return INTERNAL_ERROR;
    }
    new_condition->tag = Arithmetic;
    new_condition->Arithmetic = condition;
    ast_part->tag = While;
    ast_part->While.condition = new_condition;
    ast_part->While.body = body;
    return 0;
}
