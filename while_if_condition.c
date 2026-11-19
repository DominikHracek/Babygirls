// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

/**
 * @file while_if_condition.c
 * @brief Parser of bodies and expressions.
 */

#include "errors.h"
#include "parser.h"
#include "scanner.h"
#include <stdlib.h>
#include <string.h>

/**
 * @brief Checks whether a token is the end of a line.
 *
 * @param token The token to check
 * @return Non-zero if the token is the end of a line
 */
static int is_line_end(Token *token) { return token->type == T_LF; }

/**
 * @brief Checks whether a token is a closing parenthesis.
 *
 * @param token The token to check
 * @return Non-zero if the token is a closing parenthesis
 */
static int is_close_paren(Token *token) { return token->type == T_RIGHT_PAREN; }

/**
 * @brief Checks whether a token is a closing parenthesis or a comma.
 *
 * @param token The token to check
 * @return Non-zero if the token is a closing parenthesis or a comma
 */
static int is_close_paren_or_comma(Token *token) {
    return token->type == T_RIGHT_PAREN || token->type == T_COMMA;
}

/**
 * @brief Parses a line in a body.
 *
 * This does not parse much on its own. It decides, based on the first token,
 * what kind of line it is dealing with and calls the matching parser.
 *
 * @param self The parser
 * @param next The first token of the line, already consumed and still owned by
 * the caller
 * @param ast_part The parsed line, owned by the caller on success
 * @return 0 on success, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR or
 * INTERNAL_ERROR on error
 */
static int parse_body_part(Parser *self, Token *next, AstPart *ast_part) {
    switch (next->type) {
    case T_INTEGER:
        ast_part->tag = Statement;
        ast_part->Statement.left_side = NULL;
        ast_part->Statement.right_side.tag = ArithmeticPart_Int;
        ast_part->Statement.right_side.Int.value =
            (int)strtol(next->value, NULL, 10);
        return 0;
    case T_DOUBLE:
        ast_part->tag = Statement;
        ast_part->Statement.left_side = NULL;
        ast_part->Statement.right_side.tag = ArithmeticPart_Double;
        ast_part->Statement.right_side.Double.value = strtof(next->value, NULL);
        return 0;
    case T_STRING:
        ast_part->tag = Statement;
        ast_part->Statement.left_side = NULL;
        ast_part->Statement.right_side.tag = ArithmeticPart_String;
        ast_part->Statement.right_side.String.value = strdup(next->value);
        if (ast_part->Statement.right_side.String.value == NULL) {
            return INTERNAL_ERROR;
        }
        return 0;
    case T_LEFT_PAREN: {
        Token *peeked;
        if (peek_token(self, &peeked) == 0 && peeked->type == T_RIGHT_PAREN) {
            Token close_paren;
            next_token(self, &close_paren);
            free_token(&close_paren);
            ast_part->tag = Statement;
            ast_part->Statement.left_side = NULL;
            ast_part->Statement.right_side.tag = ArithmeticPart_Unit;
            return 0;
        }
        return SYNTACTIC_ANALYSIS_ERROR;
    }
    case T_IDENTIFIER: {
        StatementBeginning statement_beginning;
        statement_beginning.tag = StatementBeginning_Identifier;
        statement_beginning.Identifier.name = next->value;
        return parse_statement(self, statement_beginning, ast_part);
    }
    case T_KEY_WORD:
        switch (next->keyword) {
        case KW_if:
            ast_part->tag = If;
            return parse_if(self, &ast_part->If);
        case KW_return:
            ast_part->tag = Return;
            return parse_arithmetics(self, NULL, OPEN_PAREN_PRECEDENCE,
                                     is_line_end, &ast_part->Return.expression);
        case KW_val:
        case KW_var: {
            StatementBeginning statement_beginning;
            statement_beginning.tag = StatementBeginning_Mutability;
            statement_beginning.Mutability.mut = next->keyword == KW_var;
            return parse_statement(self, statement_beginning, ast_part);
        }
        case KW_while:
            return parse_while(self, ast_part);
        default:
            return SYNTACTIC_ANALYSIS_ERROR;
        }
    default:
        return SYNTACTIC_ANALYSIS_ERROR;
    }
}

int parse_body(Parser *self, short closing_indent, Ast *body) {
    int status;
    body->parts = NULL;
    body->length = 0;
    body->capacity = 0;

    Token *peeked;
    if (peek_token(self, &peeked) == 0 && peeked->type == T_LF) {
        Token end_of_statement;
        next_token(self, &end_of_statement);
        free_token(&end_of_statement);
    }
    while (peek_token(self, &peeked) == 0 &&
           (peeked->type == T_INDENT || peeked->type == T_DEDENT)) {
        Token indent_token;
        next_token(self, &indent_token);
        if (indent_token.type == T_INDENT) {
            self->indent += 1;
        } else {
            self->indent -= 1;
        }
        free_token(&indent_token);
    }

    while (self->indent > closing_indent) {
        Token next;
        if (next_token(self, &next) != 0) {
            free_ast_vec(body);
            return LEXICAL_ANALYSIS_ERROR;
        }
        if (next.type == T_EOF) {
            free_token(&next);
            break;
        }
        if (next.type == T_LF) {
            free_token(&next);
            continue;
        }
        if (next.type == T_INDENT || next.type == T_DEDENT) {
            if (next.type == T_INDENT) {
                self->indent += 1;
            } else {
                self->indent -= 1;
            }
            free_token(&next);
            continue;
        }

        AstPart body_part;
        status = parse_body_part(self, &next, &body_part);
        free_token(&next);
        if (status != 0) {
            free_ast_vec(body);
            return status;
        }
        if (ast_vec_push(body, body_part) != 0) {
            free_ast_part(&body_part);
            free_ast_vec(body);
            return INTERNAL_ERROR;
        }
    }
    return 0;
}

int parse_arithmetics(Parser *self, char *precalculated_left_side,
                      short precedence,
                      int (*breaking_token_condition)(Token *),
                      ArithmeticPart *arithmetic_part) {
    int status;
    Token left_side_token;
    if (precalculated_left_side != NULL) {
        left_side_token.type = T_IDENTIFIER;
        left_side_token.keyword = KW_0;
        left_side_token.value = strdup(precalculated_left_side);
        if (left_side_token.value == NULL) {
            return INTERNAL_ERROR;
        }
        left_side_token.line = 0;
        left_side_token.length = strlen(left_side_token.value);
        left_side_token.capacity = left_side_token.length + 1;
    } else {
        if (next_token(self, &left_side_token) != 0) {
            return LEXICAL_ANALYSIS_ERROR;
        }
        if (left_side_token.type == T_EOF) {
            free_token(&left_side_token);
            return SYNTACTIC_ANALYSIS_ERROR;
        }
    }

    ArithmeticPart left_side;
    switch (left_side_token.type) {
    case T_IDENTIFIER: {
        if (strcmp(left_side_token.value, "true") == 0) {
            left_side.tag = ArithmeticPart_Boolean;
            left_side.Boolean.value = 1;
            break;
        }
        if (strcmp(left_side_token.value, "false") == 0) {
            left_side.tag = ArithmeticPart_Boolean;
            left_side.Boolean.value = 0;
            break;
        }
        Token *peeked;
        if (peek_token(self, &peeked) == 0 && peeked->type == T_LEFT_PAREN) {
            Token open_paren;
            next_token(self, &open_paren);
            free_token(&open_paren);

            FunctionCallArguments args = {
                .items = NULL, .length = 0, .capacity = 0};
            while (peek_token(self, &peeked) == 0 && peeked->type != T_EOF &&
                   peeked->type != T_RIGHT_PAREN) {
                ArithmeticPart *arg = malloc(sizeof(ArithmeticPart));
                if (arg == NULL) {
                    free_function_call_arguments(&args);
                    free_token(&left_side_token);
                    return INTERNAL_ERROR;
                }
                status = parse_arithmetics(self, NULL, OPEN_PAREN_PRECEDENCE,
                                           is_close_paren_or_comma, arg);
                if (status != 0) {
                    free(arg);
                    free_function_call_arguments(&args);
                    free_token(&left_side_token);
                    return status;
                }
                if (peek_token(self, &peeked) == 0 && peeked->type == T_COMMA) {
                    Token comma;
                    next_token(self, &comma);
                    int comma_line = comma.line;
                    free_token(&comma);
                    if (peek_token(self, &peeked) != 0) {
                        free_arithmetic_part(arg);
                        free(arg);
                        free_function_call_arguments(&args);
                        free_token(&left_side_token);
                        return LEXICAL_ANALYSIS_ERROR;
                    }
                    if (peeked->type == T_EOF ||
                        (peeked->line == comma_line && peeked->type != T_LF &&
                         peeked->type != T_INDENT && peeked->type != T_DEDENT &&
                         peeked->type != T_IDENTIFIER &&
                         peeked->type != T_INTEGER &&
                         peeked->type != T_DOUBLE && peeked->type != T_STRING &&
                         peeked->type != T_LEFT_PAREN)) {
                        free_arithmetic_part(arg);
                        free(arg);
                        free_function_call_arguments(&args);
                        free_token(&left_side_token);
                        return SYNTACTIC_ANALYSIS_ERROR;
                    }
                }
                FunctionCallArgument argument;
                if (arg->tag == ArithmeticPart_Identifier) {
                    argument.name = arg->Identifier.name;
                    argument.data_type = NULL;
                    free(arg);
                } else {
                    argument.name = NULL;
                    argument.data_type = arg;
                }
                if (function_call_arguments_push(&args, argument) != 0) {
                    free(argument.name);
                    if (argument.data_type != NULL) {
                        free_arithmetic_part(argument.data_type);
                        free(argument.data_type);
                    }
                    free_function_call_arguments(&args);
                    free_token(&left_side_token);
                    return INTERNAL_ERROR;
                }
            }
            Token close_paren_end_of_args;
            if (next_token(self, &close_paren_end_of_args) == 0) {
                free_token(&close_paren_end_of_args);
            }
            left_side.tag = ArithmeticPart_FunctionCall;
            left_side.FunctionCall.name = strdup(left_side_token.value);
            if (left_side.FunctionCall.name == NULL) {
                free_function_call_arguments(&args);
                free_token(&left_side_token);
                return INTERNAL_ERROR;
            }
            left_side.FunctionCall.arguments = args;
        } else {
            left_side.tag = ArithmeticPart_Identifier;
            left_side.Identifier.name = strdup(left_side_token.value);
            if (left_side.Identifier.name == NULL) {
                free_token(&left_side_token);
                return INTERNAL_ERROR;
            }
        }
        break;
    }
    case T_INTEGER:
        left_side.tag = ArithmeticPart_Int;
        left_side.Int.value = (int)strtol(left_side_token.value, NULL, 10);
        break;
    case T_DOUBLE:
        left_side.tag = ArithmeticPart_Double;
        left_side.Double.value = strtof(left_side_token.value, NULL);
        break;
    case T_LEFT_PAREN: {
        Token *peeked;
        if (peek_token(self, &peeked) == 0 && peeked->type == T_RIGHT_PAREN) {
            Token close_paren;
            next_token(self, &close_paren);
            free_token(&close_paren);
            left_side.tag = ArithmeticPart_Unit;
            break;
        }
        status = parse_arithmetics(self, NULL, OPEN_PAREN_PRECEDENCE,
                                   is_close_paren, &left_side);
        if (status != 0) {
            free_token(&left_side_token);
            return status;
        }
        Token close_paren;
        if (next_token(self, &close_paren) == 0) {
            free_token(&close_paren);
        }
        break;
    }
    case T_STRING:
        left_side.tag = ArithmeticPart_String;
        left_side.String.value = strdup(left_side_token.value);
        if (left_side.String.value == NULL) {
            free_token(&left_side_token);
            return INTERNAL_ERROR;
        }
        break;
    default:
        free_token(&left_side_token);
        return SYNTACTIC_ANALYSIS_ERROR;
    }
    free_token(&left_side_token);

    while (1) {
        Token *peeked;
        if (peek_token(self, &peeked) == 0 &&
            breaking_token_condition(peeked)) {
            break;
        }

        if (peek_token(self, &peeked) != 0) {
            free_arithmetic_part(&left_side);
            return LEXICAL_ANALYSIS_ERROR;
        }
        if (peeked->type == T_EOF) {
            break;
        }
        Operation operation;
        if (operation_from_token(peeked, &operation) != 0) {
            free_arithmetic_part(&left_side);
            return SYNTACTIC_ANALYSIS_ERROR;
        }
        if (precedence_from_operation(operation) >= precedence) {
            break;
        }
        Token operation_token;
        next_token(self, &operation_token);
        free_token(&operation_token);

        ArithmeticPart *right_side = malloc(sizeof(ArithmeticPart));
        if (right_side == NULL) {
            free_arithmetic_part(&left_side);
            return INTERNAL_ERROR;
        }
        status =
            parse_arithmetics(self, NULL, precedence_from_operation(operation),
                              breaking_token_condition, right_side);
        if (status != 0) {
            free(right_side);
            free_arithmetic_part(&left_side);
            return status;
        }
        ArithmeticPart *boxed_left_side = malloc(sizeof(ArithmeticPart));
        if (boxed_left_side == NULL) {
            free_arithmetic_part(right_side);
            free(right_side);
            free_arithmetic_part(&left_side);
            return INTERNAL_ERROR;
        }
        *boxed_left_side = left_side;
        left_side.tag = ArithmeticPart_Operation;
        left_side.Operation.operation = operation;
        left_side.Operation.left_side = boxed_left_side;
        left_side.Operation.right_side = right_side;
    }
    *arithmetic_part = left_side;
    return 0;
}
