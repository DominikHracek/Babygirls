// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

/**
 * @file statement.c
 * @brief Parser of statements.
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
 * @brief Parses the left side of a variable definition.
 *
 * That is the optional explicit data type, which cannot be `Any`, and the
 * assignment sign `=`.
 *
 * @param self The parser
 * @param mutability Non-zero for `var`, zero for `val`
 * @param name Name of the variable, which is copied
 * @param left_side The parsed left side, owned by the caller on success
 * @return 0 on success, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR or
 * INTERNAL_ERROR on error
 */
static int parse_left_side_statement(Parser *self, int mutability, char *name,
                                     StatementLeftSide **left_side) {
    int status;
    DataType *data_type;
    status = read_data_type(self, &data_type);
    if (status != 0) {
        return status;
    }
    if (data_type != NULL && *data_type == DataType_Any) {
        free(data_type);
        return SYNTACTIC_ANALYSIS_ERROR;
    }

    Token equal;
    status = expect_token(self, T_EQUALS, &equal);
    if (status != 0) {
        free(data_type);
        return status;
    }
    free_token(&equal);

    *left_side = malloc(sizeof(StatementLeftSide));
    if (*left_side == NULL) {
        free(data_type);
        return INTERNAL_ERROR;
    }
    (*left_side)->tag = StatementLeftSide_VariableDefinition;
    (*left_side)->VariableDefinition.name = strdup(name);
    if ((*left_side)->VariableDefinition.name == NULL) {
        free(*left_side);
        free(data_type);
        return INTERNAL_ERROR;
    }
    (*left_side)->VariableDefinition.data_type = data_type;
    (*left_side)->VariableDefinition.mutability = mutability;
    return 0;
}

int parse_statement(Parser *self, StatementBeginning statement_beginning,
                    AstPart *ast_part) {
    int status;
    StatementLeftSide *left_side;
    if (statement_beginning.tag == StatementBeginning_Mutability) {
        Token name_token;
        status = expect_token(self, T_IDENTIFIER, &name_token);
        if (status != 0) {
            return status;
        }
        status =
            parse_left_side_statement(self, statement_beginning.Mutability.mut,
                                      name_token.value, &left_side);
        free_token(&name_token);
        if (status != 0) {
            return status;
        }
    } else {
        char *name = statement_beginning.Identifier.name;
        Token *peeked;
        int peek_status = peek_token(self, &peeked);
        if (peek_status == 0 && peeked->type == T_EOF) {
            char *identifier_name = strdup(name);
            if (identifier_name == NULL) {
                return INTERNAL_ERROR;
            }
            ast_part->tag = Statement;
            ast_part->Statement.left_side = NULL;
            ast_part->Statement.right_side.tag = ArithmeticPart_Identifier;
            ast_part->Statement.right_side.Identifier.name = identifier_name;
            return 0;
        }
        if (peek_status == 0 && peeked->type == T_EQUALS) {
            Token equal_sign;
            next_token(self, &equal_sign);
            free_token(&equal_sign);
            left_side = malloc(sizeof(StatementLeftSide));
            if (left_side == NULL) {
                return INTERNAL_ERROR;
            }
            left_side->tag = StatementLeftSide_Identifier;
            left_side->Identifier.name = strdup(name);
            if (left_side->Identifier.name == NULL) {
                free(left_side);
                return INTERNAL_ERROR;
            }
        } else {
            ArithmeticPart right_side;
            status = parse_arithmetics(self, name, OPEN_PAREN_PRECEDENCE,
                                       is_line_end, &right_side);
            if (status != 0) {
                return status;
            }
            ast_part->tag = Statement;
            ast_part->Statement.left_side = NULL;
            ast_part->Statement.right_side = right_side;
            return 0;
        }
    }

    ArithmeticPart right_side;
    status = parse_arithmetics(self, NULL, OPEN_PAREN_PRECEDENCE, is_line_end,
                               &right_side);
    if (status != 0) {
        free_statement_left_side(left_side);
        return status;
    }

    ast_part->tag = Statement;
    ast_part->Statement.left_side = left_side;
    ast_part->Statement.right_side = right_side;
    return 0;
}
