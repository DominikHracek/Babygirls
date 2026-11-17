#include "parser.h"
#include "scanner.h"
#include <stdlib.h>

static int is_then_token(Token *token) {
    return token->type == T_KEY_WORD && token->keyword == KW_then;
}

int parse_if(Parser *self, AstPart *ast_part) {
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

    AstPart *new_condition = malloc(sizeof(AstPart));
    if (new_condition == NULL) {
        free_ast_vec(&body);
        free_arithmetic_part(&condition);
        return 1;
    }
    new_condition->tag = Arithmetic;
    new_condition->Arithmetic = condition;
    ast_part->tag = If;
    ast_part->If.condition = new_condition;
    ast_part->If.body = body;
    return 0;
}
