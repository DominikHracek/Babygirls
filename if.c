/**
 * @file if.c
 * @brief Parser of if statements.
 */

#include "parser.h"
#include "scanner.h"
#include <stdio.h>
#include <stdlib.h>

/**
 * @brief Checks whether a token is the `then` keyword.
 *
 * @param token The token to check
 * @return Non-zero if the token is the `then` keyword
 */
static int is_then_token(Token *token) {
    return token->type == T_KEY_WORD && token->keyword == KW_then;
}

/**
 * @brief Parses the else branch of an if statement, if there is one.
 *
 * An `else if` branch is stored as an `else` with an if statement inside, which
 * means the same.
 *
 * @param self The parser
 * @param else_statement The parsed branch, NULL if there is no `else`, owned by
 * the caller otherwise
 * @return 0 on success, 1 on error
 */
static int parse_else(Parser *self, Else **else_statement) {
    *else_statement = NULL;
    Token *peeked;
    if (peek_token(self, &peeked) != 0 || peeked->type != T_KEY_WORD ||
        peeked->keyword != KW_else) {
        return 0;
    }
    Token else_token;
    next_token(self, &else_token);
    free_token(&else_token);

    Else *new_else = malloc(sizeof(Else));
    if (new_else == NULL) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }
    if (peek_token(self, &peeked) == 0 && peeked->type == T_KEY_WORD &&
        peeked->keyword == KW_if) {
        Token if_token;
        next_token(self, &if_token);
        free_token(&if_token);

        IfStatement *if_statement = malloc(sizeof(IfStatement));
        if (if_statement == NULL) {
            fprintf(stderr, "out of memory\n");
            free(new_else);
            return 1;
        }
        if (parse_if(self, if_statement) != 0) {
            free(if_statement);
            free(new_else);
            return 1;
        }
        new_else->tag = Else_ElseIf;
        new_else->ElseIf = if_statement;
    } else {
        short else_indent = self->indent;
        Ast body;
        if (parse_body(self, else_indent, &body) != 0) {
            free(new_else);
            return 1;
        }
        new_else->tag = Else_Else_Statement;
        new_else->Else_Statement.body = body;
    }
    *else_statement = new_else;
    return 0;
}

int parse_if(Parser *self, IfStatement *if_statement) {
    ArithmeticPart condition;
    if (parse_arithmetics(self, NULL, OPEN_PAREN_PRECEDENCE, is_then_token,
                          &condition) != 0) {
        return 1;
    }

    Token then_token;
    if (expect_keyword(self, KW_then, &then_token) != 0) {
        free_arithmetic_part(&condition);
        return 1;
    }
    free_token(&then_token);
    short if_indent = self->indent;
    Ast body;
    if (parse_body(self, if_indent, &body) != 0) {
        free_arithmetic_part(&condition);
        return 1;
    }
    Token *peeked;
    while (peek_token(self, &peeked) == 0 &&
           (peeked->type == T_INDENT || peeked->type == T_DEDENT)) {
        Token else_indent;
        next_token(self, &else_indent);
        if (else_indent.type == T_INDENT) {
            self->indent += 1;
        } else {
            self->indent -= 1;
        }
        free_token(&else_indent);
    }
    if (self->indent != if_indent) {
        free_ast_vec(&body);
        free_arithmetic_part(&condition);
        return 1;
    }
    Else *else_statement;
    if (parse_else(self, &else_statement) != 0) {
        free_ast_vec(&body);
        free_arithmetic_part(&condition);
        return 1;
    }

    AstPart *if_condition = malloc(sizeof(AstPart));
    if (if_condition == NULL) {
        if (else_statement != NULL) {
            free_else(else_statement);
        }
        free_ast_vec(&body);
        free_arithmetic_part(&condition);
        return 1;
    }
    if_condition->tag = Arithmetic;
    if_condition->Arithmetic = condition;
    if_statement->condition = if_condition;
    if_statement->body = body;
    if_statement->else_statement = else_statement;
    return 0;
}
