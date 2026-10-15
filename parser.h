#ifndef PARSER_H
#define PARSER_H

#include "scanner.h"
#include <iso646.h>
#include <stdlib.h>

typedef struct AstPart AstPart;

typedef struct {
    AstPart *parts;
    int length;
    int capacity;
} Ast;

typedef struct {
    Ast ast;
    Token peeked;
    int peeked_status;
    int has_peeked;
} Parser;

typedef enum {
    Int,
    String,
    Double,
    Unit,
} DataType;

typedef enum {
    Import,
} AstPartTag;

struct AstPart {
    AstPartTag tag;
    union {
        struct {
            char *name;
        } Import;
    };
};

int parse(Parser *self, Ast *ast);

void free_parser(Parser *self);

int ast_push(Parser *self, AstPart astpart);

int init_parser(Parser *self);

int next_token(Parser *self, Token *token);

int peek_token(Parser *self, Token **token);

int data_type_from_token(const Token *token, DataType *data_type);

void free_ast_vec(Ast *ast);

void free_ast_part(AstPart *ast_part);

int parse_unknown(Parser *self, Ast *ast);

int parse_function(Parser *self, AstPart *ast_part);

int parse_import(Parser *self, AstPart *ast_part);

#endif
