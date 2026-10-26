#include "parser.h"
#include "scanner.h"
#include <stdio.h>
#include <stdlib.h>

static int parse_right_side(Parser *self, Token *closing_token,
                            ArithmeticPart *arithmetic_part) {
    ArithmeticPart *right_side = NULL;
    int right_side_length = 0;
    Token *peeked;
    if (peek_token(self, &peeked) != 0 || peeked->type == T_EOF ||
        peeked->type == T_LF ||
        (closing_token != NULL && token_equals(closing_token, peeked))) {
        return 1;
    }
    Token next;
    next_token(self, &next);
    switch (next.type) {
    case T_DOUBLE:
    case T_IDENTIFIER:
    case T_INTEGER: {
        int status = arithmetic_part_from_token(self, &next, arithmetic_part);
        free_token(&next);
        return status;
    }
    case T_LEFT_PAREN: {
        free_token(&next);
        if (peek_token(self, &peeked) == 0 && peeked->type == T_RIGHT_PAREN) {
            Token close_paren;
            next_token(self, &close_paren);
            free_token(&close_paren);
            arithmetic_part->tag = ArithmeticPart_Unit;
            return 0;
        }
        Token closing = {.type = T_RIGHT_PAREN,
                         .keyword = KW_0,
                         .value = NULL,
                         .line = 0,
                         .length = 0,
                         .capacity = 0};
        return parse_right_side(self, &closing, arithmetic_part);
    }
    case T_MULTIPLY:
    case T_DIVIDED:
    case T_MINUS:
    case T_PLUS:
    case T_EQUALS:
    case T_GREATER:
    case T_GREATER_EQUAL:
    case T_LESS_EQUAL:
        fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__, __LINE__);
        abort();
    case T_LESS: {
        free_token(&next);
        if (right_side_length == 0) {
            return 1;
        }
        ArithmeticPart *left_side = malloc(sizeof(ArithmeticPart));
        if (left_side == NULL) {
            free(right_side);
            return 1;
        }
        right_side_length -= 1;
        *left_side = right_side[right_side_length];
        ArithmeticPart *right_side_part = malloc(sizeof(ArithmeticPart));
        if (right_side_part == NULL) {
            free_arithmetic_part(left_side);
            free(left_side);
            free(right_side);
            return 1;
        }
        if (parse_right_side(self, NULL, right_side_part) != 0) {
            free(right_side_part);
            free_arithmetic_part(left_side);
            free(left_side);
            free(right_side);
            return 1;
        }
        arithmetic_part->tag = ArithmeticPart_Operation;
        arithmetic_part->Operation.operation = Operation_Less;
        arithmetic_part->Operation.left_side = left_side;
        arithmetic_part->Operation.right_side = right_side_part;
        free(right_side);
        return 0;
    }
    default:
        free_token(&next);
        return 1;
    }
}

static int parse_condition(Parser *self, AstPart *ast_part) {
    ArithmeticPart *condition = NULL;
    while (1) {
        Token *peeked;
        if (peek_token(self, &peeked) != 0 || peeked->type == T_EOF ||
            (peeked->type == T_KEY_WORD && peeked->keyword == KW_do)) {
            break;
        }
        Token next;
        next_token(self, &next);
        switch (next.type) {
        case T_DOUBLE:
        case T_IDENTIFIER: {
            ArithmeticPart *new_condition = malloc(sizeof(ArithmeticPart));
            if (new_condition == NULL) {
                free_token(&next);
                if (condition != NULL) {
                    free_arithmetic_part(condition);
                    free(condition);
                }
                return 1;
            }
            int status = arithmetic_part_from_token(self, &next, new_condition);
            free_token(&next);
            if (status != 0) {
                free(new_condition);
                if (condition != NULL) {
                    free_arithmetic_part(condition);
                    free(condition);
                }
                return 1;
            }
            if (condition != NULL) {
                free_arithmetic_part(condition);
                free(condition);
            }
            condition = new_condition;
            break;
        }
        case T_INTEGER:
        case T_STRING:
        case T_LEFT_PAREN:
        case T_MULTIPLY:
        case T_DIVIDED:
        case T_MINUS:
        case T_PLUS:
        case T_EQUALS:
        case T_GREATER_EQUAL:
        case T_LESS_EQUAL:
            fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__, __LINE__);
            abort();
        case T_KEY_WORD:
            if (next.keyword == KW_Unit) {
                fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__,
                        __LINE__);
                abort();
            }
            free_token(&next);
            if (condition != NULL) {
                free_arithmetic_part(condition);
                free(condition);
            }
            return 1;
        case T_GREATER: {
            free_token(&next);
            ArithmeticPart *left_side = condition;
            if (left_side == NULL) {
                return 1;
            }
            condition = NULL;
            ArithmeticPart *right_side = malloc(sizeof(ArithmeticPart));
            if (right_side == NULL) {
                free_arithmetic_part(left_side);
                free(left_side);
                return 1;
            }
            if (parse_right_side(self, NULL, right_side) != 0) {
                free(right_side);
                free_arithmetic_part(left_side);
                free(left_side);
                return 1;
            }
            ArithmeticPart *new_condition = malloc(sizeof(ArithmeticPart));
            if (new_condition == NULL) {
                free_arithmetic_part(right_side);
                free(right_side);
                free_arithmetic_part(left_side);
                free(left_side);
                return 1;
            }
            new_condition->tag = ArithmeticPart_Operation;
            new_condition->Operation.operation = Operation_Greater;
            new_condition->Operation.left_side = left_side;
            new_condition->Operation.right_side = right_side;
            condition = new_condition;
            break;
        }
        case T_LESS: {
            free_token(&next);
            ArithmeticPart *left_side = condition;
            if (left_side == NULL) {
                return 1;
            }
            condition = NULL;
            ArithmeticPart *right_side = malloc(sizeof(ArithmeticPart));
            if (right_side == NULL) {
                free_arithmetic_part(left_side);
                free(left_side);
                return 1;
            }
            if (parse_right_side(self, NULL, right_side) != 0) {
                free(right_side);
                free_arithmetic_part(left_side);
                free(left_side);
                return 1;
            }
            ArithmeticPart *new_condition = malloc(sizeof(ArithmeticPart));
            if (new_condition == NULL) {
                free_arithmetic_part(right_side);
                free(right_side);
                free_arithmetic_part(left_side);
                free(left_side);
                return 1;
            }
            new_condition->tag = ArithmeticPart_Operation;
            new_condition->Operation.operation = Operation_Less;
            new_condition->Operation.left_side = left_side;
            new_condition->Operation.right_side = right_side;
            condition = new_condition;
            break;
        }
        default:
            free_token(&next);
            if (condition != NULL) {
                free_arithmetic_part(condition);
                free(condition);
            }
            return 1;
        }
    }
    if (condition == NULL) {
        return 1;
    }
    ast_part->tag = Arithmetic;
    ast_part->Arithmetic = *condition;
    free(condition);
    return 0;
}

int parse_while(Parser *self, AstPart *ast_part) {
    AstPart condition;
    if (parse_condition(self, &condition) != 0) {
        return 1;
    }
    short while_indent = self->indent;

    Token do_token;
    if (expect_keyword(self, KW_do, &do_token) != 0) {
        free_ast_part(&condition);
        return 1;
    }
    free_token(&do_token);

    Token end_of_statement;
    if (expect_token(self, T_LF, &end_of_statement) != 0) {
        free_ast_part(&condition);
        return 1;
    }
    free_token(&end_of_statement);

    if (expect_indent(self) != 0) {
        free_ast_part(&condition);
        return 1;
    }

    Ast body = {.parts = NULL, .length = 0, .capacity = 0};
    while (while_indent < self->indent) {
        Token next;
        if (next_token(self, &next) != 0) {
            free_ast_vec(&body);
            free_ast_part(&condition);
            return 1;
        }
        if (next.type == T_EOF) {
            free_token(&next);
            continue;
        }

        AstPart temp;
        int status = parse_unknown(self, &next, &temp);
        free_token(&next);
        if (status == 2) {
            continue;
        } else if (status == 1) {
            free_ast_vec(&body);
            free_ast_part(&condition);
            return 1;
        }
        if (ast_vec_push(&body, temp) != 0) {
            free_ast_part(&temp);
            free_ast_vec(&body);
            free_ast_part(&condition);
            return 1;
        }
    }

    AstPart *new_condition = malloc(sizeof(AstPart));
    if (new_condition == NULL) {
        free_ast_vec(&body);
        free_ast_part(&condition);
        return 1;
    }
    *new_condition = condition;
    ast_part->tag = While;
    ast_part->While.condition = new_condition;
    ast_part->While.body = body;
    return 0;
}
