#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "hashtable.h"
#include "parser.h"
#include "symtable.h"
extern int main_count;
int semantic_parse(Parser *self);
static int function_handling(Parser *self, AstPart function);
static int variable_definition_handling(Parser *self, StatementLeftSide *definition,
                                        DataType rightside_datatype);
static DataType variable_type(Symbol *entry);
static int variable_identifier_handling(Parser *self, StatementLeftSide *identication,
                                        DataType rightside_datatype);
int expression_type(Parser *self, ArithmeticPart *arithmetic, DataType *rightside_datatype);
int statement_handling(Parser *self, AstPart statement);
int analyze_ast(Parser *self, Ast *ast);
static int if_all_branches_return(IfStatement *s);
#endif
