/**
* @file scnanner.h
* @author Veronika Cerna  <xcernav00>
* @brief Hlavickovy soubor pro program lexikalniho analyzatoru jazyka IFJ26
*/

#ifndef SCANNER_H
#define SCANNER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/**
* @brief Pomocnny enum pro identifikci klicovych slov. Zakladni nastaveni KW_,
* pokud se nejedna o token klicoveho slova.
*/
typedef enum {
    KW_0,
    /*zakladni zadani*/
    KW_def,
    KW_do,
    KW_Double,
    KW_else,
    KW_if,
    KW_import,
    KW_Int,
    KW_return,
    KW_String,
    KW_then,
    KW_Unit,
    KW_val,
    KW_var,
    KW_while,
    /*rozsireni*/ 
    KW_Boolean,
    KW_case,
    KW_class,
    KW_extension,
    KW_for,
    KW_List,
    KW_match,
    KW_type

} tKeyword;

/**
* @brief Druhy tokenu
*/
typedef enum {
    T_0,

    T_KEY_WORD,
    T_IDENTIFIER,
    T_INTEGER,
    T_DOUBLE,
    T_STRING,
    T_EOF,              ///< konec souboru
    T_LF,               ///< konec logickeho radku
    T_INDENT,           ///< zacatek odsazeneho bloku
    T_DEDENT,           ///< konec odsazeneho bloku

    T_LEFT_PAREN,       ///< (
    T_RIGHT_PAREN,      ///< )
 
    T_MULTIPLY,         ///< *
    T_DIVIDED,          ///< /
    T_PLUS,             ///< +
    T_MINUS,            ///< -
    T_LESS,             ///< <
    T_LESS_EQUAL,       ///< <=
    T_GREATER,          ///< >
    T_GREATER_EQUAL,    ///< >=
    T_EQUALS,           ///< =
    T_IS_EQUAL,         ///< ==
    T_IS_NOT_EQUAL,     ///< !=
 
    T_COMMA,            ///< ,
    T_SEMICOLON,        ///< ;
    T_COLON,            ///< :
    T_DOT,              ///< .
    T_AT,               ///< @

    T_AND,              ///< &&
    T_OR                ///< ||

} tType;
/**
* @brief Struktura jednotliveho tokenu ktery je vracen scannerem
*/
typedef struct Token {
    tType type; ///< typ tokenu
    tKeyword keyword; ///< druh klicoveho slova
    char *value;///< text tokenu
    int line;///< radek na kterem se token nachazi         
    size_t length; ///<pocet znaku ve textu tokenu
    size_t capacity; ///< velikost alokovaneho pole pro value (v bajtech)
} Token;

/** 
* @brief Inicializace tokenu a nastaveni typu tokenu na T_0, KW_0 a prazdnou valu
* @param Token token pro inicializaci
*/
void init_token(Token *token);

/**
* @brief Pridani znaku na konec, valu, ppopripade zvetesni kapacity valu
* @param Token token do jehoz value ze znak prida
* @param char c znak ktery se prida 
*/
void add_char(Token *token, char c);

/**
* @brief Uvolneni pameti tokenu
* @param Token token pro vuolneni
*/
void free_token(Token *token);

/**
* @brief Zjisti, jestli se jedna o klicove slovo nebo identifikator
* @param str Text identifikatoru
* @return Odpovidajici klicove slovo */
tKeyword match_kw(const char *str);

/**
* @brief Ohlasi lexikalni chyby a ukonci program
* Vypise zpravu na stderr, pripadne uvolni token
* @param Token tokenk uvolneni, nebo NULL
* @param line Cislo radku kde chyba nastala */
void lex_error(Token *token, int line);

/**
* @brief Nacteni dalsiho tokenu ze standardniho vstupu
* 1 volani == 1 token
* @param Token token
* @return 0 pri bezchybnem probehnuti funkce, 1 pokud nastane lexikalni error
*/
int get_next_token(Token *token);

#endif