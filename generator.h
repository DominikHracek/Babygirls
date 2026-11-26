/**
 * @file generator.h
 * @author Lucie Kolářová  <xkolarl00>
 * @brief Hlavičkový soubor pro program generátor kódu jazyka IFJ26.
 */

#ifndef GENERATOR_H
#define GENERATOR_H

#include "parser.h"

int generate_code(Ast *ast); //hl. funkce pro generovani IFJcode26 z ast

#endif