/**
 * @file if.c
 * @author Dominik Hráček <xhraced00>
 * @brief Parser příkazů if.
 */

#include "errors.h"
#include "parser.h"
#include "scanner.h"
#include <stdio.h>
#include <stdlib.h>

/**
 * @brief Zkontroluje, zda je token klíčovým slovem `then`.
 *
 * @param token Kontrolovaný token
 * @return Nulová hodnota, pokud token není klíčovým slovem `then`,
 * jinak nenulová
 */
static int is_then_token(Token *token) {
    return token->type == T_KEY_WORD && token->keyword == KW_then;
}

/**
 * @brief Sestaví else větev příkazu if, pokud existuje.
 *
 * Větev `else if` se ukládá jako `else` s příkazem if uvnitř *

 * @param self Parser
 * @param else_statement Sestavená větev nebo NULL pokud `else` neexistuje
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR
 * nebo INTERNAL_ERROR v případě chyby
 */
static int parse_else(Parser *self, Else **else_statement) {
    int status;
    *else_statement = NULL;
    Token *peeked;
    if (peek_token(self, &peeked) != 0) {
        return LEXICAL_ANALYSIS_ERROR;
    }
    if (peeked->type != T_KEY_WORD || peeked->keyword != KW_else) {
        return 0;
    }
    Token else_token;
    if (next_token(self, &else_token) != 0) {
        return LEXICAL_ANALYSIS_ERROR;
    }
    free_token(&else_token);

    Else *new_else = malloc(sizeof(Else));
    if (new_else == NULL) {
        fprintf(stderr, "out of memory\n");
        return INTERNAL_ERROR;
    }
    if (peek_token(self, &peeked) != 0) {
        free(new_else);
        return LEXICAL_ANALYSIS_ERROR;
    }
    if (peeked->type == T_KEY_WORD && peeked->keyword == KW_if) {
        Token if_token;
        if (next_token(self, &if_token) != 0) {
            free(new_else);
            return LEXICAL_ANALYSIS_ERROR;
        }
        free_token(&if_token);

        IfStatement *if_statement = malloc(sizeof(IfStatement));
        if (if_statement == NULL) {
            fprintf(stderr, "out of memory\n");
            free(new_else);
            return INTERNAL_ERROR;
        }
        status = parse_if(self, if_statement);
        if (status != 0) {
            free(if_statement);
            free(new_else);
            return status;
        }
        new_else->tag = Else_ElseIf;
        new_else->ElseIf = if_statement;
    } else {
        short else_indent = self->indent;
        Token line_feed;
        status = expect_token(self, T_LF, &line_feed);
        if (status != 0) {
            free(new_else);
            return status;
        }
        free_token(&line_feed);
        Token indent_token;
        status = expect_token(self, T_INDENT, &indent_token);
        if (status != 0) {
            free(new_else);
            return status;
        }
        free_token(&indent_token);
        self->indent += 1;
        Ast body;
        status = parse_body(self, else_indent, &body);
        if (status != 0) {
            free(new_else);
            return status;
        }
        new_else->tag = Else_Else_Statement;
        new_else->Else_Statement.body = body;
    }
    *else_statement = new_else;
    return 0;
}

int parse_if(Parser *self, IfStatement *if_statement) {
    int status;
    ArithmeticPart condition;
    status = parse_arithmetics(self, NULL, is_then_token, &condition);
    if (status != 0) {
        return status;
    }

    Token then_token;
    status = expect_keyword(self, KW_then, &then_token);
    if (status != 0) {
        free_arithmetic_part(&condition);
        return status;
    }
    free_token(&then_token);
    short if_indent = self->indent;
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
    status = parse_body(self, if_indent, &body);
    if (status != 0) {
        free_arithmetic_part(&condition);
        return status;
    }
    if (body.length == 0) {
        free_ast_vec(&body);
        free_arithmetic_part(&condition);
        return SYNTACTIC_ANALYSIS_ERROR;
    }
    Token *peeked;
    if (peek_token(self, &peeked) != 0) {
        free_ast_vec(&body);
        free_arithmetic_part(&condition);
        return LEXICAL_ANALYSIS_ERROR;
    }
    while (peeked->type == T_INDENT || peeked->type == T_DEDENT) {
        Token else_indent;
        if (next_token(self, &else_indent) != 0) {
            free_ast_vec(&body);
            free_arithmetic_part(&condition);
            return LEXICAL_ANALYSIS_ERROR;
        }
        if (else_indent.type == T_INDENT) {
            self->indent += 1;
        } else {
            self->indent -= 1;
        }
        free_token(&else_indent);
        if (peek_token(self, &peeked) != 0) {
            free_ast_vec(&body);
            free_arithmetic_part(&condition);
            return LEXICAL_ANALYSIS_ERROR;
        }
    }
    if (peeked->type == T_KEY_WORD &&
        peeked->keyword == KW_else && self->indent != if_indent) {
        free_ast_vec(&body);
        free_arithmetic_part(&condition);
        return SYNTACTIC_ANALYSIS_ERROR;
    }
    Else *else_statement;
    status = parse_else(self, &else_statement);
    if (status != 0) {
        free_ast_vec(&body);
        free_arithmetic_part(&condition);
        return status;
    }

    AstPart *if_condition = malloc(sizeof(AstPart));
    if (if_condition == NULL) {
        if (else_statement != NULL) {
            free_else(else_statement);
        }
        free_ast_vec(&body);
        free_arithmetic_part(&condition);
        return INTERNAL_ERROR;
    }
    if_condition->tag = Arithmetic;
    if_condition->Arithmetic = condition;
    if_statement->condition = if_condition;
    if_statement->body = body;
    if_statement->else_statement = else_statement;
    return 0;
}
