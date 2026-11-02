/**
* @file scnanner.h
* @author Veronika Černá  <xcernav00>
* @brief Hlavičkový soubor pro program lexikálního analyzátoru jazyka IFJ26.
*/

#ifndef SCANNER_H
#define SCANNER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/**
* @brief Pomocný enum pro identifikci klíčových slov. Základní nastavení KW_0,
* pokud se nejedná o token klíčového slova.
*/
typedef enum {
    KW_0,
    /*základní zadání*/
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
    /*rozšíření*/ 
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
    T_LF,               ///< konec logického řádku
    T_INDENT,           ///< začátek odsazeného bloku
    T_DEDENT,           ///< konec odsazeného bloku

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
* @brief Struktura jednotlivého tokenu který je vrácen scannerem.
*/
typedef struct Token {
    tType type; ///< typ tokenu
    tKeyword keyword; ///< druh klíčového slova
    char *value;///< text tokenu
    int line;///< řádek na kterém se token nachází         
    size_t length; ///<počet znaků ve textu tokenu
    size_t capacity; ///< velikost alokovaného pole pro value (v bajtech)
} Token;

/** 
* @brief Inicializace tokenu a nastavení typu tokenu na T_0, KW_0 a prázdnou value.
* @param Token token pro inicializaci.
*/
void init_token(Token *token);

/**
* @brief Přidání znaku na konec value, popřípadě zvětesní kapacity value.
* @param Token token do jehož value ze znak přidá.
* @param char c znak který se přidá .
*/
void add_char(Token *token, char c);

/**
* @brief Uvolnění paměti tokenu.
* @param Token token pro uvolnění.
*/
void free_token(Token *token);

/**
* @brief Zjistí, jestli se jedná o klíčové slovo nebo identifikátor.
* @param str Text identifikátoru.
* @return Odpovídající klíčové slovo. */
tKeyword match_kw(const char *str);

/**
* @brief Ohlásí lexikální chybu,
* vypíše zprávu na stderr, případně uvolní token.
* @param Token tokenk uvolnění, nebo NULL.
* @param line Číslo řádku kde chyba nastala 
*/
void lex_error(Token *token, int line);

/**
* @brief Načtení dalšího tokenu ze standardního vstupu.
* 1 volání == 1 token .
* @param Token Výsledný token.
* @return 0 při bezchybném proběhnutí funkce, 1 pokud nastane lexikální error.
*/
int get_next_token(Token *token);

#endif