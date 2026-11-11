#include "parser.h"
#include "scanner.h"
#include <stdlib.h>

typedef struct {
    ArithmeticPart **items;
    int length;
    int capacity;
} ArithmeticPartStack;

static void free_heap_arithmetic_part(ArithmeticPart *arithmetic_part) {
    if (arithmetic_part != NULL) {
        free_arithmetic_part(arithmetic_part);
        free(arithmetic_part);
    }
}

static void free_stack(ArithmeticPartStack *stack) {
    for (int i = 0; i < stack->length; i++) {
        free_heap_arithmetic_part(stack->items[i]);
    }
    free(stack->items);
}

static int stack_push(ArithmeticPartStack *stack, ArithmeticPart *item) {
    if (stack->length >= stack->capacity) {
        int new_capacity = stack->capacity == 0 ? 8 : stack->capacity * 2;
        ArithmeticPart **new_items =
            realloc(stack->items, new_capacity * sizeof(ArithmeticPart *));
        if (new_items == NULL) {
            free_heap_arithmetic_part(item);
            return 1;
        }
        stack->items = new_items;
        stack->capacity = new_capacity;
    }
    stack->items[stack->length] = item;
    stack->length += 1;
    return 0;
}

static int stack_pop(ArithmeticPartStack *stack, ArithmeticPart **item) {
    if (stack->length == 0) {
        return 1;
    }
    stack->length -= 1;
    *item = stack->items[stack->length];
    return 0;
}

static ArithmeticPart *new_operation(Operation operation,
                                     ArithmeticPart *left_side) {
    ArithmeticPart *right_side = malloc(sizeof(ArithmeticPart));
    ArithmeticPart *result = malloc(sizeof(ArithmeticPart));
    if (right_side == NULL || result == NULL) {
        free(right_side);
        free(result);
        free_heap_arithmetic_part(left_side);
        return NULL;
    }
    right_side->tag = ArithmeticPart_Unit;
    result->tag = ArithmeticPart_Operation;
    result->Operation.operation = operation;
    result->Operation.left_side = left_side;
    result->Operation.right_side = right_side;
    return result;
}

static int perform_operation(ArithmeticPart **operation_in_progress,
                             ArithmeticPartStack *stack, Operation operation) {
    ArithmeticPart *arithmetic_part;
    if (stack_pop(stack, &arithmetic_part) == 0) {
        if (arithmetic_part != NULL &&
            arithmetic_part->tag == ArithmeticPart_Identifier) {
            ArithmeticPart *result = new_operation(operation, arithmetic_part);
            if (result == NULL) {
                return 1;
            }
            return stack_push(stack, result);
        } else if (arithmetic_part != NULL &&
                   arithmetic_part->tag == ArithmeticPart_Int) {
            ArithmeticPart *result = new_operation(operation, arithmetic_part);
            if (result == NULL) {
                return 1;
            }
            return stack_push(stack, result);
        } else if (arithmetic_part != NULL &&
                   arithmetic_part->tag == ArithmeticPart_Double) {
            ArithmeticPart *result = new_operation(operation, arithmetic_part);
            if (result == NULL) {
                return 1;
            }
            return stack_push(stack, result);
        } else if (arithmetic_part != NULL &&
                   arithmetic_part->tag == ArithmeticPart_Operation) {
            ArithmeticPart *result = new_operation(operation, arithmetic_part);
            if (result == NULL) {
                return 1;
            }
            return stack_push(stack, result);
        }
        free_heap_arithmetic_part(arithmetic_part);
        return 0;
    }

    ArithmeticPart *taken = *operation_in_progress;
    *operation_in_progress = NULL;
    if (taken != NULL) {
        if (taken->tag == ArithmeticPart_Identifier) {
            *operation_in_progress = new_operation(operation, taken);
            if (*operation_in_progress == NULL) {
                return 1;
            }
        } else if (taken->tag == ArithmeticPart_Int) {
            *operation_in_progress = new_operation(operation, taken);
            if (*operation_in_progress == NULL) {
                return 1;
            }
        } else if (taken->tag == ArithmeticPart_Double) {
            *operation_in_progress = new_operation(operation, taken);
            if (*operation_in_progress == NULL) {
                return 1;
            }
        } else if (taken->tag == ArithmeticPart_Operation) {
            *operation_in_progress = new_operation(operation, taken);
            if (*operation_in_progress == NULL) {
                return 1;
            }
        } else {
            free_heap_arithmetic_part(taken);
        }
    }
    return 0;
}

static int perform_literal(ArithmeticPart **operation_in_progress,
                           ArithmeticPartStack *stack,
                           ArithmeticPart *literal) {
    ArithmeticPart *popped_literal;
    if (stack_pop(stack, &popped_literal) == 0) {
        if (popped_literal != NULL &&
            popped_literal->tag == ArithmeticPart_Operation) {
            free_heap_arithmetic_part(popped_literal->Operation.right_side);
            popped_literal->Operation.right_side = literal;
            return stack_push(stack, popped_literal);
        } else {
            free_heap_arithmetic_part(popped_literal);
            if (stack_push(stack, NULL) != 0) {
                free_heap_arithmetic_part(literal);
                return 1;
            }
            return stack_push(stack, literal);
        }
    } else {
        ArithmeticPart *taken = *operation_in_progress;
        *operation_in_progress = NULL;
        if (taken != NULL && taken->tag == ArithmeticPart_Operation) {
            free_heap_arithmetic_part(taken->Operation.right_side);
            taken->Operation.right_side = literal;
            *operation_in_progress = taken;
        } else {
            free_heap_arithmetic_part(taken);
            *operation_in_progress = literal;
        }
        return 0;
    }
}

static int is_allowed(Token *preceeding_token,
                      Token *checked_token_to_be_used) {
    if (preceeding_token == NULL) {
        switch (checked_token_to_be_used->type) {
        case T_LEFT_PAREN:
        case T_INTEGER:
        case T_DOUBLE:
        case T_IDENTIFIER:
            return 1;
        default:
            return 0;
        }
    }
    switch (preceeding_token->type) {
    case T_INTEGER:
    case T_DOUBLE:
    case T_IDENTIFIER:
    case T_RIGHT_PAREN:
        switch (checked_token_to_be_used->type) {
        case T_PLUS:
        case T_MINUS:
        case T_MULTIPLY:
        case T_DIVIDED:
        case T_RIGHT_PAREN:
        case T_LESS:
        case T_LESS_EQUAL:
        case T_GREATER:
        case T_GREATER_EQUAL:
        case T_EQUALS:
            return 1;
        default:
            return 0;
        }
    case T_PLUS:
    case T_MINUS:
    case T_MULTIPLY:
    case T_DIVIDED:
    case T_LESS:
    case T_LESS_EQUAL:
    case T_GREATER:
    case T_GREATER_EQUAL:
    case T_EQUALS:
        switch (checked_token_to_be_used->type) {
        case T_IDENTIFIER:
        case T_INTEGER:
        case T_DOUBLE:
        case T_LEFT_PAREN:
            return 1;
        default:
            return 0;
        }
    case T_LEFT_PAREN:
        switch (checked_token_to_be_used->type) {
        case T_INTEGER:
        case T_DOUBLE:
        case T_IDENTIFIER:
        case T_LEFT_PAREN:
            return 1;
        default:
            return 0;
        }
    default:
        return 0;
    }
}

static int parse_condition(Parser *self, ArithmeticPart *condition) {
    int status = 1;
    ArithmeticPart *operation_in_progress = NULL;
    Token *prev_token = NULL;
    ArithmeticPartStack stack = {.items = NULL, .length = 0, .capacity = 0};

    while (1) {
        Token *peeked;
        if (peek_token(self, &peeked) != 0 || peeked->type == T_EOF ||
            (peeked->type == T_KEY_WORD && peeked->keyword == KW_do)) {
            break;
        }
        Token next;
        next_token(self, &next);
        if (!is_allowed(prev_token, &next)) {
            free_token(&next);
            goto cleanup;
        }
        if (prev_token != NULL) {
            free_token(prev_token);
            free(prev_token);
        }
        if (clone_token(&next, &prev_token) != 0) {
            free_token(&next);
            goto cleanup;
        }

        switch (next.type) {
        case T_INTEGER:
        case T_DOUBLE:
        case T_IDENTIFIER: {
            ArithmeticPart *literal = malloc(sizeof(ArithmeticPart));
            if (literal == NULL) {
                free_token(&next);
                goto cleanup;
            }
            int literal_status =
                arithmetic_part_from_token(self, &next, literal);
            free_token(&next);
            if (literal_status != 0) {
                free(literal);
                goto cleanup;
            }
            if (perform_literal(&operation_in_progress, &stack, literal) != 0) {
                goto cleanup;
            }
            break;
        }
        case T_PLUS:
            free_token(&next);
            if (perform_operation(&operation_in_progress, &stack,
                                  Operation_Addition) != 0) {
                goto cleanup;
            }
            break;
        case T_MINUS:
            free_token(&next);
            if (perform_operation(&operation_in_progress, &stack,
                                  Operation_Subtraction) != 0) {
                goto cleanup;
            }
            break;
        case T_MULTIPLY:
            free_token(&next);
            if (perform_operation(&operation_in_progress, &stack,
                                  Operation_Multiplication) != 0) {
                goto cleanup;
            }
            break;
        case T_DIVIDED:
            free_token(&next);
            if (perform_operation(&operation_in_progress, &stack,
                                  Operation_Division) != 0) {
                goto cleanup;
            }
            break;
        case T_GREATER:
            free_token(&next);
            if (perform_operation(&operation_in_progress, &stack,
                                  Operation_Greater) != 0) {
                goto cleanup;
            }
            break;
        case T_GREATER_EQUAL:
            free_token(&next);
            if (perform_operation(&operation_in_progress, &stack,
                                  Operation_GreaterEqual) != 0) {
                goto cleanup;
            }
            break;
        case T_LESS:
            free_token(&next);
            if (perform_operation(&operation_in_progress, &stack,
                                  Operation_Less) != 0) {
                goto cleanup;
            }
            break;
        case T_LESS_EQUAL:
            free_token(&next);
            if (perform_operation(&operation_in_progress, &stack,
                                  Operation_LessEqual) != 0) {
                goto cleanup;
            }
            break;
        case T_LEFT_PAREN:
            free_token(&next);
            if (stack_push(&stack, NULL) != 0) {
                goto cleanup;
            }
            break;
        case T_RIGHT_PAREN: {
            free_token(&next);
            ArithmeticPart *arithmetic_part;
            if (stack_pop(&stack, &arithmetic_part) == 0) {
                if (arithmetic_part == NULL) {
                    goto cleanup;
                }
                ArithmeticPart *open_paren;
                if (stack_pop(&stack, &open_paren) == 0) {
                    free_heap_arithmetic_part(open_paren);
                }
                ArithmeticPart *operation;
                if (stack_pop(&stack, &operation) == 0) {
                    if (operation != NULL &&
                        operation->tag == ArithmeticPart_Operation) {
                        free_heap_arithmetic_part(
                            operation->Operation.right_side);
                        operation->Operation.right_side = arithmetic_part;
                        if (stack_push(&stack, operation) != 0) {
                            goto cleanup;
                        }
                    } else {
                        free_heap_arithmetic_part(operation);
                        if (stack_push(&stack, NULL) != 0) {
                            free_heap_arithmetic_part(arithmetic_part);
                            goto cleanup;
                        }
                        if (stack_push(&stack, arithmetic_part) != 0) {
                            goto cleanup;
                        }
                    }
                } else {
                    operation = operation_in_progress;
                    operation_in_progress = NULL;
                    if (operation != NULL &&
                        operation->tag == ArithmeticPart_Operation) {
                        free_heap_arithmetic_part(
                            operation->Operation.right_side);
                        operation->Operation.right_side = arithmetic_part;
                        operation_in_progress = operation;
                    } else {
                        free_heap_arithmetic_part(operation);
                        operation_in_progress = arithmetic_part;
                    }
                }
            }
            break;
        }
        default:
            free_token(&next);
            goto cleanup;
        }
    }
    if (operation_in_progress == NULL) {
        goto cleanup;
    }
    *condition = *operation_in_progress;
    free(operation_in_progress);
    operation_in_progress = NULL;
    status = 0;

cleanup:
    free_heap_arithmetic_part(operation_in_progress);
    free_stack(&stack);
    if (prev_token != NULL) {
        free_token(prev_token);
        free(prev_token);
    }
    return status;
}

int parse_while(Parser *self, AstPart *ast_part) {
    ArithmeticPart condition;
    if (parse_condition(self, &condition) != 0) {
        return 1;
    }
    short while_indent = self->indent;

    Token do_token;
    if (expect_keyword(self, KW_do, &do_token) != 0) {
        free_arithmetic_part(&condition);
        return 1;
    }
    free_token(&do_token);

    Token end_of_statement;
    if (expect_token(self, T_LF, &end_of_statement) != 0) {
        free_arithmetic_part(&condition);
        return 1;
    }
    free_token(&end_of_statement);

    if (expect_indent(self) != 0) {
        free_arithmetic_part(&condition);
        return 1;
    }

    Ast body = {.parts = NULL, .length = 0, .capacity = 0};
    while (while_indent < self->indent) {
        Token next;
        if (next_token(self, &next) != 0) {
            free_ast_vec(&body);
            free_arithmetic_part(&condition);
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
            free_arithmetic_part(&condition);
            return 1;
        }
        if (ast_vec_push(&body, temp) != 0) {
            free_ast_part(&temp);
            free_ast_vec(&body);
            free_arithmetic_part(&condition);
            return 1;
        }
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
