/**
 * @file semantic.h
 * @author Maľar Samuel  <xmalars00>
 * @brief Hlavičkový soubor sémantického analyzátoru jazyka IFJ26.
 */
#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "hashtable.h"
#include "parser.h"
#include "symtable.h"
/**
 * @brief Počet dosud nalezených funkcí s anotací \@main.
 *
 * Podle zadání musí být v programu právě jedna taková funkce.
 */
extern int main_count;
/**
 * @brief Zkontroluje definici funkce včetně jejího těla a návratového typu.
 */
int function_handling(Parser *self, AstPart function);
/**
 * @brief Zkontroluje definici proměnné (`val` nebo `var`) a vloží ji do tabulky
 * symbolů.
 */
int variable_definition_handling(Parser *self, StatementLeftSide *definition,
                                 DataType rightside_datatype);
/**
 * @brief Zjistí datový typ proměnné uložené v tabulce symbolů.
 */
DataType variable_type(Symbol *entry);
/**
 * @brief Zkontroluje přiřazení hodnoty do existující proměnné.
 */
int variable_identifier_handling(Parser *self, StatementLeftSide *identication,
                                 DataType rightside_datatype);
/**
 * @brief Určí datový typ výrazu a zkontroluje jeho sémantickou správnost.
 */
int expression_type(Parser *self, ArithmeticPart *arithmetic,
                    DataType *rightside_datatype);
/**
 * @brief Zkontroluje jeden příkaz: výraz na pravé straně a případně definici či
 * přiřazení.
 */
int statement_handling(Parser *self, AstPart statement);
/**
 * @brief Rekursivne zkontroluje AST. A to at uz cele (s importem a funkcemi)
 * nebo jako cast AST (napriklad telo funkce nebo if statementu)
 */
int analyze_ast(Parser *self, Ast *ast);
/**
 * @brief Zjistí, zda všechny větve příkazu `if` končí příkazem `return`.
 */
int if_all_branches_return(IfStatement *s);
/**
 * @brief Ověří, zda je hodnota daného typu kompatibilní s očekávaným typem.
 */
int compare_datatypes(DataType left_side_target, DataType right_side_value);
/**
 * @brief Ověří, zda lze dva operandy použít společně v jedné operaci.
 */
int operation_datatype_check(DataType left_side_target,
                             DataType right_side_value);
/**
 * @brief Zjistí, zda blok končí příkazem `return` na všech cestách.
 */
int function_ends_with_return(Ast *body);
/**
 * @brief Zjistí, zda všechny větve příkazu `if` končí příkazem `return`.
 */
int if_all_branches_return(IfStatement *s);
/**
 * @brief Zkontroluje cyklus `while`: podmínku a tělo cyklu.
 */
int while_handling(Parser *self, AstPart condition);
/**
 * @brief Zkontroluje příkaz `if` včetně větví `else` a `else if`.
 */
int if_handling(Parser *self, AstPart condition);
#endif
