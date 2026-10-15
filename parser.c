// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

#include "parser.h"
#include "scanner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int init_parser(Parser *self) {
    AstPart *ast_part = malloc(sizeof(AstPart) * 8);
    if (ast_part == NULL) {
        return 1;
    }
    self->ast.length = 0;
    self->ast.capacity = 8;
    self->ast.parts = ast_part;
    self->has_peeked = 0;
    return 0;
}

void free_parser(Parser *self) {
    free_ast_vec(&self->ast);
    if (self->has_peeked && self->peeked_status == 0) {
        free_token(&self->peeked);
    }
}

int ast_push(Parser *self, AstPart astpart) {
    if (self->ast.length >= self->ast.capacity) {
        printf("%d - %d\n", self->ast.length, self->ast.capacity);
        int new_capacity = self->ast.capacity * 2;
        AstPart *new_parser =
            realloc(self->ast.parts, new_capacity * sizeof(AstPart));
        if (new_parser == NULL) {
            return 1;
        }
        self->ast.parts = new_parser;
        self->ast.capacity = new_capacity;
    }
    self->ast.parts[self->ast.length] = astpart;
    self->ast.length += 1;
    return 0;
}

int next_token(Parser *self, Token *token) {
    if (self->has_peeked) {
        *token = self->peeked;
        self->has_peeked = 0;
        return self->peeked_status;
    }
    if (get_next_token(token) != 0) {
        return 1;
    }
    return 0;
}

void free_ast_vec(Ast *ast) {
    for (int i = 0; i < ast->length; i++) {
        free_ast_part(&ast->parts[i]);
    }
    free(ast->parts);
}

void free_ast_part(AstPart *ast_part) {
    switch (ast_part->tag) {
    case Import:
        free(ast_part->Import.name);
        break;
    }
}

int parse(Parser *self, Ast *ast) {
    AstPart import;
    if (parse_import(self, &import) != 0) {
        return 1;
    }
    if (ast_push(self, import) != 0) {
        free_ast_part(&import);
        return 1;
    }
    return parse_unknown(self, ast);
}

int parse_unknown(Parser *self, Ast *ast) {
    while (1) {
        Token token;
        if (next_token(self, &token) != 0) {
            return 1;
        }
        if (token.type == T_EOF) {
            free_token(&token);
            break;
        }

        switch (token.type) {
        case T_KEY_WORD:
            switch (token.keyword) {
            case KW_import: {
                free_token(&token);
                AstPart import;
                if (parse_import(self, &import) != 0) {
                    return 1;
                }
                if (ast_push(self, import) != 0) {
                    free_ast_part(&import);
                    return 1;
                }
                break;
            }
            case KW_def:
            case KW_do:
            case KW_Double:
            case KW_else:
            case KW_if:
            case KW_Int:
            case KW_return:
            case KW_String:
            case KW_then:
            case KW_Unit:
            case KW_val:
            case KW_var:
            case KW_while:
                fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__,
                        __LINE__);
                abort();
            default:
                free_token(&token);
                return 1;
            }
            break;
        case T_DOUBLE:
        case T_IDENTIFIER:
        case T_INTEGER:
        case T_STRING:
        case T_LEFT_PAREN:
        case T_RIGHT_PAREN:
        case T_DOT:
        case T_MULTIPLY:
        case T_COLON:
        case T_SEMICOLON:
        case T_COMMA:
        case T_MINUS:
        case T_PLUS:
        case T_EQUALS:
        case T_GREATER:
        case T_LESS:
        case T_AT:
            fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__, __LINE__);
            abort();
        default:
            free_token(&token);
            return 1;
        }
    }
    fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__, __LINE__);
    abort();
}

int parse_import(Parser *self, AstPart *ast_part) {
    Token import_token;
    if (next_token(self, &import_token) != 0) {
        return 1;
    }
    if (import_token.type != T_KEY_WORD || import_token.keyword != KW_import) {
        free_token(&import_token);
        return 1;
    }
    free_token(&import_token);

    Token identifier;
    if (next_token(self, &identifier) != 0) {
        return 1;
    }
    if (identifier.type != T_IDENTIFIER) {
        free_token(&identifier);
        return 1;
    }
    char *name = strdup(identifier.value);
    free_token(&identifier);
    if (name == NULL) {
        return 1;
    }

    int is_error = 0;
    Token next;
    if (next_token(self, &next) == 0) {
        if (next.type == T_EOF || next.type != T_DOT) {
            is_error = 1;
        } else {
            Token asterisk;
            if (next_token(self, &asterisk) == 0) {
                if (asterisk.type == T_EOF || asterisk.type != T_MULTIPLY) {
                    is_error = 1;
                }
                free_token(&asterisk);
            }
        }
        free_token(&next);
    }
    if (is_error) {
        free(name);
        return 1;
    }

    ast_part->tag = Import;
    ast_part->Import.name = name;
    return 0;
}
