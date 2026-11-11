#include "parser.h"
#include "scanner.h"
#include <stdlib.h>

int parse_while(Parser *self, AstPart *ast_part) {
    ArithmeticPart condition;
    Token condition_token = {.type = T_KEY_WORD,
                             .keyword = KW_do,
                             .value = NULL,
                             .line = 0,
                             .length = 0,
                             .capacity = 0};
    if (parse_condition(self, &condition_token, &condition) != 0) {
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
    ast_part->If.condition = new_condition;
    ast_part->If.body = body;
    return 0;
}
