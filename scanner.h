#ifndef SCANNER_H
#define SCANNER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    KW_0,
    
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
    // pro rozsireni
    KW_Boolean,
    KW_case,
    KW_class,
    KW_extension,
    KW_for,
    KW_List,
    KW_match,
    KW_type

} tKeyword;

typedef enum {
    T_0,

    T_KEY_WORD,
    T_IDENTIFIER,
    T_INTEGER,
    T_DOUBLE,
    T_STRING,
    T_EOF,
    T_LF,            // konec logickeho radku
    T_INDENT,        // zacatek odsazeneho bloku
    T_DEDENT,        // konec odszeneho bloku 

    T_LEFT_PAREN,    
    T_RIGHT_PAREN,  

    T_MULTIPLY,
    T_DIVIDED,      
    T_PLUS,
    T_MINUS,
    T_LESS,
    T_LESS_EQUAL,
    T_GREATER,
    T_GREATER_EQUAL,
    T_IS_EQUAL,      
    T_IS_NOT_EQUAL,  
    T_EQUALS,        

    T_COMMA,
    T_SEMICOLON,
    T_COLON,
    T_DOT,
    T_AT

} tType;

typedef struct Token {
    tType type;
    tKeyword keyword;
    char *value;     
    int line;         
    size_t length;
    size_t capacity;
} Token;

void init_token(Token *token);
void add_char(Token *token, char c);
void free_token(Token *token);
tKeyword match_kw(const char *str);

void lex_error(Token *token, int line);

// Vrati 0 a naplni token. Volajici musi token po pouziti uvolnit pomoci free_token().
int get_next_token(Token *token);

#endif