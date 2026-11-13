#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "parser.h"

int semantic_parse(Parser *self);
int analyze_ast(Parser *self, Ast *ast);
int function_call(AstPart call);

#endif
