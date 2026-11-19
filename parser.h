/**
 * @file parser.h
 * @author Dominik Hráček <xhraced00>
 * @brief Datové struktury parseru a deklarace všech funkcí parseru.
 *
 * Parser čte tokeny ze scanneru a sestavuje z nich abstraktní
 * syntaktický strom (AST).
 */

#ifndef PARSER_H
#define PARSER_H

#include "scanner.h"
#include <iso646.h>
#include <stdlib.h>

typedef struct VariableDataType VariableDataType;

typedef struct ArithmeticPart ArithmeticPart;

/**
 * @brief Datový typ proměnné nebo parametru, bez znalosti její hodnoty.
 */
typedef enum {
    DataType_Any, /**< Libovolný typ, každý datový typ se na něj může převést */
    DataType_Int, /**< Celé číslo */
    DataType_String,  /**< Řetězec */
    DataType_Double,  /**< Číslo s plovoucí čárkou */
    DataType_Boolean, /**< Boolovská hodnota */
    DataType_Unit,    /**< Datový typ funkce, která nevrací žádnou hodnotu */
} DataType;

/**
 * @brief Parametr v signature funkce.
 *
 * `x: Int` v podpisu funkce se sestaví jako `name == "x"` a
 * `*data_type == DataType_Int`.
 */
typedef struct {
    char *name;          /**< Název parametru, NULL pro vestavěné funkce */
    DataType *data_type; /**< Datový typ parametru alokovaný na heapu */
} FunctionSignatureArgument;

/**
 * @brief Dynamické pole všech parametrů signature funkce.
 *
 * Obsahuje `length` položek a má místo pro `capacity` položek.
 * Kapacita je 8 po první vložce a zdvojnásobí se pokaždé,
 * když je pole plné.
 */
typedef struct {
    FunctionSignatureArgument *items; /**< Parametry */
    int length;                       /**< Počet uložených parametrů */
    int capacity;                     /**< Počet parametrů, které se vejdou */
} FunctionSignatureArguments;

/**
 * @brief Signature funkce.
 *
 * Obsahuje, zda je funkce `@main`, její název, její parametry
 * a její return typ.
 */
typedef struct {
    int is_main;                     /**< Nenulová hodnota pro funkci `@main` */
    char *name;                      /**< Název funkce */
    FunctionSignatureArguments args; /**< Parametry funkce */
    DataType return_type;            /**< Datový typ, který funkce vrací */
} FunctionSignature;

/**
 * @brief Argument v volání funkce.
 *
 * Pokud je argument identifikátor, např. `x` v `print(x)`,
 * `name` obsahuje identifikátor a `data_type` je NULL, protože
 * datový typ proměnné není známý při syntaktické analýze,
 * pouze při sémantické analýze. Jinak, např. `"arg"` v
 * `print("arg")`, `name` je NULL a `data_type` obsahuje
 * sestavený výraz.
 */
typedef struct {
    char *name;                /**< Identifikátor, nebo NULL */
    ArithmeticPart *data_type; /**< Výraz, nebo NULL */
} FunctionCallArgument;

/**
 * @brief Dynamické pole všech argumentů volání funkce.
 *
 * Roste stejně jako FunctionSignatureArguments.
 */
typedef struct {
    FunctionCallArgument *items; /**< Argumenty */
    int length;                  /**< Počet uložených argumentů */
    int capacity;                /**< Počet argumentů, které se vejdou */
} FunctionCallArguments;

/**
 * @brief Symbolová tabulka se všemi názvy proměnných a funkcí.
 */
typedef struct Symtable Symtable;

typedef struct AstPart AstPart;

/**
 * @brief Dynamické pole AstPart, tj. celý AST nebo tělo funkce,
 * příkazu if, else nebo while.
 *
 * Obsahuje `length` částí a má místo pro `capacity` částí.
 * Kapacita je 8 po první vložce a zdvojnásobí se pokaždé,
 * když je pole plné.
 */
typedef struct {
    AstPart *parts; /**< Části */
    int length;     /**< Počet uložených částí */
    int capacity;   /**< Počet částí, které se vejdou */
} Ast;

/**
 * @brief Priorita otevírací závorky.
 *
 * Je větší než priorita jakékoliv operace, takže výraz sestavený
 * s jejím použitím může ukončit pouze její ukončovací token.
 */
#define OPEN_PAREN_PRECEDENCE (255)

/**
 * @brief Stav parseru během sestavování zdrojového kódu.
 *
 * Parser posouvá scanner dále. Do symbolové tabulky se během sestavování
 * vkládají pouze podpisy funkcí. To umožňuje nepřímou rekurzi, kde A volá B a B
 * volá A: jedna z nich musí být nutně níže ve zdrojovém kódu,
 * takže obě musí být známé před sémantickou analýzou.
 */
typedef struct {
    Ast ast;            /**< AST sestavený dosud */
    Token peeked;       /**< Token přečtený funkcí peek_token() */
    int peeked_status;  /**< Stav scanneru pro nahlédnutý token */
    int has_peeked;     /**< Nenulová hodnota, pokud byl peek_token() použit */
    short indent;       /**< Aktuální úroveň odsazení */
    Symtable *symtable; /**< Symbolová tabulka se všemi nalezenými názvy */
    short main_found;   /**< Počet nalezených funkcí `@main` */
} Parser;

/**
 * @brief Čím začíná příkaz.
 */
typedef enum {
    StatementBeginning_Identifier, /**< Identifikátor, ne definice */
    StatementBeginning_Mutability, /**< Klíčové slovo `var` nebo `val` */
} StatementBeginningTag;

/**
 * @brief Začátek příkazu a jeho informace.
 *
 * Příkaz začíná buď identifikátorem, tj. je to přiřazení do proměnné
 * nebo volání funkce, nebo klíčovým slovem `var`/`val`, tj. definuje
 * proměnnou.
 */
typedef struct {
    StatementBeginningTag tag; /**< Který člen union je použit */
    union {
        /** Název identifikátoru */
        struct {
            char *name;
        } Identifier;

        /** Mutabilita: nenulová pro `var`, nulová pro `val` */
        struct {
            int mut;
        } Mutability;
    };
} StatementBeginning;

/**
 * @brief Tag pro DataTypeWithValue.
 */
typedef enum {
    DataTypeWithValue_Int,     /**< Celé číslo */
    DataTypeWithValue_String,  /**< Řetězec */
    DataTypeWithValue_Double,  /**< Číslo s plovoucí čárkou */
    DataTypeWithValue_Boolean, /**< Boolovská hodnota */
    DataTypeWithValue_Unit,    /**< Unit, který nemá žádnou hodnotu */
} DataTypeWithValueTag;

/**
 * @brief Datový typ spolu s jeho hodnotou.
 *
 * Toto je totéž jako DataType, ale hodnota je známá v době kompilace,
 * např. v `var x: Int = 4`.
 */
typedef struct {
    DataTypeWithValueTag tag; /**< Který člen union je v užití */
    union {
        /** Hodnota celého čísla */
        struct {
            int value;
        } Int;

        /** Řetězec alokovaný v heapu */
        struct {
            char *value;
        } String;

        /** Hodnota čísla s plovoucí řádovou částí */
        struct {
            float value;
        } Double;

        /** Boolovská hodnota, nenulová pro true */
        struct {
            int value;
        } Boolean;
    };
} DataTypeWithValue;

/**
 * @brief Tag pro VariableDataType.
 */
typedef enum {
    Known,   /**< Hodnota je známá v době kompilace */
    Unknown, /**< V době kompilace je znám pouze datový typ */
} VariableDataTypeTag;

/**
 * @brief Zda je datový typ proměnné známý spolu s jeho hodnotou
 * v době kompilace, nebo zda je znám pouze datový typ.
 */
struct VariableDataType {
    VariableDataTypeTag tag; /**< Který člen union je v užití */
    union {
        DataTypeWithValue Known; /**< Datový typ a jeho hodnota */
        DataType Unknown;        /**< Pouze datový typ */
    };
};

/**
 * @brief Aritmetická, vztahová nebo logická operace.
 */
typedef enum {
    Operation_Addition,
    Operation_Subtraction,
    Operation_Multiplication,
    Operation_Division,
    Operation_Less,
    Operation_LessEqual,
    Operation_Greater,
    Operation_GreaterEqual,
    Operation_NotEqual,
    Operation_Equal,
    Operation_Or,
    Operation_And,
} Operation;

/**
 * @brief Tag pro ArithmeticPart.
 */
typedef enum {
    ArithmeticPart_Operation,    /**< Operace na dvou výrazech */
    ArithmeticPart_Int,          /**< Celé číslo */
    ArithmeticPart_Double,       /**< Číslo s plovoucí řádovou částí */
    ArithmeticPart_String,       /**< Řetězec */
    ArithmeticPart_Boolean,      /**< Boolovská hodnota */
    ArithmeticPart_Identifier,   /**< Název proměnné */
    ArithmeticPart_FunctionCall, /**< Volání funkce s argumenty */
    ArithmeticPart_Unit,         /**< Unit */
} ArithmeticPartTag;

/**
 * @brief Výraz spolu s jeho hodnotou.
 *
 * Výrazem je literál, identifikátor, volání funkce nebo operace
 * na dvou jiných výrazech. Jakmile je výraz zcela sestaven,
 * je to jeden vnořený ArithmeticPart.
 */
struct ArithmeticPart {
    ArithmeticPartTag tag; /**< Který člen union je v užití */
    union {
        /**
         * Operace na dvou jiných výrazech
         *
         * Obě strany jsou alokovány v heapu, protože mohou být
         * operacemi také.
         */
        struct {
            Operation operation;        /**< Co má být provedeno */
            ArithmeticPart *left_side;  /**< Levá strana operace */
            ArithmeticPart *right_side; /**< Pravá strana operace */
        } Operation;

        /** Hodnota celého čísla */
        struct {
            int value;
        } Int;

        /** Hodnota čísla s plovoucí řádovou částí */
        struct {
            float value;
        } Double;

        /** Řetězec alokovaný v heapu */
        struct {
            char *value;
        } String;

        /** Boolovská hodnota, nenulová pro true */
        struct {
            int value;
        } Boolean;

        /** Název proměnné nebo funkce */
        struct {
            char *name;
        } Identifier;

        /** Volání funkce `name` */
        struct {
            char *name;                      /**< Název funkce */
            FunctionCallArguments arguments; /**< Argumenty volání */
        } FunctionCall;
    };
};

/**
 * @brief Tag pro StatementLeftSide.
 */
typedef enum {
    StatementLeftSide_VariableDefinition, /**< Začíná klíčovým slovem `var` nebo
                                             `val` */
    StatementLeftSide_Identifier,         /**< Již definovaná proměnná */
} StatementLeftSideTag;

/**
 * @brief Levá strana příkazu.
 *
 * Jde o vše vlevo od znaku přiřazení `=`. Příkaz nemá žádnou levou stranu,
 * jako je implicitní návrat funkce, nebo má jednu z těchto.
 */
typedef struct {
    StatementLeftSideTag tag; /**< Který člen union je v užití */
    union {
        /** Definice proměnné */
        struct {
            char *name; /**< Název proměnné */
            DataType *
                data_type; /**< Explicitní datový typ, nebo NULL, pokud žádný */
            int mutability; /**< Nenulová pro `var`, nulová pro `val` */
        } VariableDefinition;

        /** Přiřazení do již definované proměnné */
        struct {
            char *name; /**< Název proměnné */
        } Identifier;
    };
} StatementLeftSide;

typedef struct IfStatement IfStatement;

typedef struct Else Else;

/**
 * @brief Tag pro Else.
 */
typedef enum {
    Else_Else_Statement, /**< Závěrečné `else` */
    Else_ElseIf,         /**< `else if`, tj. `else` s if uvnitř */
} ElseTag;

/**
 * @brief Příkaz if s podmínkou, tělem a volitelnou větvi else.
 */
struct IfStatement {
    AstPart *condition;   /**< Podmínka if alokovaná v heapu */
    Ast body;             /**< Tělo provedené, když je podmínka pravdivá */
    Else *else_statement; /**< Větev else, NULL, pokud neexistuje */
};

/**
 * @brief Větev else příkazu if, buď `else` nebo `else if`.
 */
struct Else {
    ElseTag tag; /**< Který člen union je v užití */
    union {
        /** Závěrečné `else` s jeho tělem */
        struct {
            Ast body;
        } Else_Statement;

        /** `else if`, uloženo jako příkaz if, který obsahuje */
        IfStatement *ElseIf;
    };
};

/**
 * @brief Tag pro AstPart.
 */
typedef enum {
    Function,   /**< Definice funkce */
    Import,     /**< Import */
    If,         /**< Příkaz if */
    While,      /**< Smyčka while */
    Statement,  /**< Příkaz */
    Arithmetic, /**< Výraz, např. podmínka if nebo while, nebo
                   pravá strana příkazu */
    Return,     /**< Příkaz return */
} AstPartTag;

/**
 * @brief Část AST: funkce, import, if, smyčka while atd.
 */
struct AstPart {
    AstPartTag tag; /**< Který člen union je v užití */
    union {
        /** Funkce s jejím podpisem a tělem */
        struct {
            FunctionSignature signature; /**< Podpis funkce */
            Ast body;                    /**< Tělo funkce */
        } Function;

        /** Import modulu `name` */
        struct {
            char *name;
        } Import;

        /** Příkaz if */
        IfStatement If;

        /** Smyčka while s podmínkou a tělem */
        struct {
            AstPart *condition; /**< Podmínka smyčky alokovaná v heapu */
            Ast body;           /**< Tělo provedené, dokud podmínka platí */
        } While;

        /** Příkaz, např. definice proměnné, přiřazení nebo volání */
        struct {
            StatementLeftSide *left_side; /**< Levá strana, nebo NULL */
            ArithmeticPart right_side;    /**< Pravá strana, výraz */
        } Statement;

        /** Výraz */
        ArithmeticPart Arithmetic;

        /** Příkaz return s vraceným výrazem */
        struct {
            ArithmeticPart expression;
        } Return;
    };
};

/**
 * @brief Sestaví celý zdrojový kód ze scanneru.
 *
 * Zdrojový kód má být přesně jeden import následovaný libovolným počtem
 * definic funkcí až do konce souboru. Import se pouze zkontroluje,
 * zda má platnou formu, jeho název se zde nevaliduje.
 *
 * @param self Parser, výsledné AST je uloženo v jeho poli `ast`
 * @return 0 při úspěchu, jinak kód první nalezené chyby:
 * LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR, REDEFINED_SEMANTICS
 * nebo INTERNAL_ERROR
 */
int parse(Parser *self);

/**
 * @brief Uvolní parser a vše v něm.
 *
 * To uvolní AST rekurzivně, symbolovou tabulku a nahlédnutý token,
 * pokud existuje.
 *
 * @param self Parser k uvolnění
 */
void free_parser(Parser *self);

/**
 * @brief Přidá AstPart do hlavního AST, tj. import nebo funkci.
 *
 * @param self Parser, do jehož AST se přidává
 * @param astpart Část k přidání, při úspěchu vlastněná AST
 * @return 0 při úspěchu, INTERNAL_ERROR, pokud se nepodařilo alokovat paměť
 */
int ast_push(Parser *self, AstPart astpart);

/**
 * @brief Přidá AstPart do Ast.
 *
 * Toto je totéž jako ast_push(), ale funguje s libovolným Ast,
 * např. tělem funkce, if nebo while, zatímco ast_push() se používá
 * výhradně pro hlavní AST.
 *
 * @param ast Ast, do kterého se přidává
 * @param ast_part Část k přidání, při úspěchu vlastněná Ast
 * @return 0 při úspěchu, INTERNAL_ERROR, pokud se nepodařilo alokovat paměť
 */
int ast_vec_push(Ast *ast, AstPart ast_part);

/**
 * @brief Inicializuje parser.
 *
 * Předem alokuje místo pro 8 AstPartů, resetuje stav a vytvoří
 * symbolovou tabulku s vestavěnými funkcemi.
 *
 * @param self Parser k inicializaci
 * @return 0 při úspěchu, INTERNAL_ERROR, pokud se nepodařilo alokovat paměť
 */
int init_parser(Parser *self);

/**
 * @brief Vrátí další token ze scanneru.
 *
 * Pokud byl token nahlédnut, je vrácen bez posunutí scanneru,
 * jinak se scanner posune.
 *
 * @param self Parser
 * @param token Další token, vlastněný volajícím kódem, který ho musí
 * uvolnit pomocí free_token()
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR při lexikální chybě
 */
int next_token(Parser *self, Token *token);

/**
 * @brief Nahlédne další token ze scanneru bez jeho spotřebování.
 *
 * Scanner se posune a token se uloží jako nahlédnutý, takže další volání
 * next_token() nebo peek_token() ho vrátí znovu bez posunutí scanneru.
 *
 * @param self Parser
 * @param token Ukazatel na nahlédnutý token, vlastněný parserem, takže ho
 * nelze uvolnit a lze ho použít pouze do dalšího volání next_token()
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR při lexikální chybě
 */
int peek_token(Parser *self, Token **token);

/**
 * @brief Porovná dvě operace podle síly vazby.
 *
 * - Násobení a dělení se váží silněji než sčítání a odčítání,
 *   takže `a * b + c` je `(a * b) + c`.
 * - Vztahové operátory se váží silněji než rovnostní, rovnost se váží
 *   silněji než `&&` a `&&` se váží silněji než `||`, takže
 *   `a && b || c` je `(a && b) || c`.
 * - Operace stejného druhu se porovnávají jako rovné.
 *
 * @param operation Operace k porovnání
 * @param other Operace, se kterou se porovnává
 * @return 1, pokud se `operation` váží slaběji než `other`, 0, pokud se
 * obě váží stejně, a -1, pokud se `operation` váží silněji než `other`
 */
int operation_compare(Operation operation, Operation other);

/**
 * @brief Převádí token na Operation.
 *
 * @param token Token k převodu
 * @param operation Výsledná operace
 * @return 0 při úspěchu, SYNTACTIC_ANALYSIS_ERROR, pokud token není
 * operátorem
 */
int operation_from_token(const Token *token, Operation *operation);

/**
 * @brief Vrátí číselnou prioritu operace.
 *
 * Čím nižší číslo, tím silněji se operace váže. Hodnoty jsou založeny
 * na https://en.wikipedia.org/wiki/Order_of_operations#Programming_languages
 *
 * @param operation Operace
 * @return Priorita operace
 */
short precedence_from_operation(Operation operation);

/**
 * @brief Převádí token na datový typ.
 *
 * Převod je založen na klíčovém slovu tokenu. `Any` není klíčové slovo,
 * takže se rozpozná podle textu identifikátoru.
 *
 * @param token Token k převodu
 * @param data_type Výsledný datový typ
 * @return 0 při úspěchu, SYNTACTIC_ANALYSIS_ERROR, pokud token není
 * datovým typem
 */
int data_type_from_token(const Token *token, DataType *data_type);

/**
 * @brief Přidá parametr do parametrů podpisu funkce.
 *
 * @param self Parametry, do kterých se přidává
 * @param argument Parametr k přidání, při úspěchu vlastněný `self`
 * @return 0 při úspěchu, INTERNAL_ERROR, pokud se nepodařilo alokovat paměť
 */
int function_signature_arguments_push(FunctionSignatureArguments *self,
                                      FunctionSignatureArgument argument);

/**
 * @brief Přidá argument do argumentů volání funkce.
 *
 * @param self Argumenty, do kterých se přidává
 * @param argument Argument k přidání, při úspěchu vlastněný `self`
 * @return 0 při úspěchu, INTERNAL_ERROR, pokud se nepodařilo alokovat paměť
 */
int function_call_arguments_push(FunctionCallArguments *self,
                                 FunctionCallArgument argument);

/**
 * @brief Uvolní všechny AstParty v Ast a jeho pole.
 *
 * @param ast Ast k uvolnění, samotná struktura se neuvolňuje
 */
void free_ast_vec(Ast *ast);

/**
 * @brief Uvolní obsah AstPart.
 *
 * Těla funkcí, if a while se uvolňují rekurzivně.
 *
 * @param ast_part Část k uvolnění, samotná struktura se neuvolňuje
 */
void free_ast_part(AstPart *ast_part);

/**
 * @brief Uvolní obsah IfStatement, včetně větve else.
 *
 * @param if_statement Příkaz if k uvolnění, samotná struktura se neuvolňuje
 */
void free_if(IfStatement *if_statement);

/**
 * @brief Uvolní větev else, včetně samotné struktury.
 *
 * @param else_statement Větev else k uvolnění
 */
void free_else(Else *else_statement);

/**
 * @brief Uvolní obsah ArithmeticPart.
 *
 * Obě strany operace se uvolňují rekurzivně.
 *
 * @param arithmetic_part Výraz k uvolnění, samotná struktura se neuvolňuje
 */
void free_arithmetic_part(ArithmeticPart *arithmetic_part);

/**
 * @brief Uvolní všechny parametry podpisu funkce a jejich pole.
 *
 * @param arguments Parametry k uvolnění, samotná struktura se neuvolňuje
 */
void free_function_signature_arguments(FunctionSignatureArguments *arguments);

/**
 * @brief Uvolní všechny argumenty volání funkce a jejich pole.
 *
 * @param arguments Argumenty k uvolnění, samotná struktura se neuvolňuje
 */
void free_function_call_arguments(FunctionCallArguments *arguments);

/**
 * @brief Uvolní levou stranu příkazu, včetně samotné struktury.
 *
 * To uvolní název a datový typ definice proměnné, nebo název
 * identifikátoru.
 *
 * @param left_side Levá strana k uvolnění
 */
void free_statement_left_side(StatementLeftSide *left_side);

/**
 * @brief Vytvoří hlubokou kopii parametru podpisu funkce.
 *
 * @param argument Parametr ke zkopírování
 * @param copy Kopie, vlastněná volajícím kódem
 * @return 0 při úspěchu, INTERNAL_ERROR, pokud se nepodařilo alokovat paměť
 */
int copy_function_signature_argument(FunctionSignatureArgument *argument,
                                     FunctionSignatureArgument *copy);

/**
 * @brief Vytvoří hlubokou kopii všech parametrů podpisu funkce.
 *
 * @param arguments Parametry ke zkopírování
 * @param copy Kopie, vlastněná volajícím kódem
 * @return 0 při úspěchu, INTERNAL_ERROR, pokud se nepodařilo alokovat paměť
 */
int copy_function_signature_arguments(FunctionSignatureArguments *arguments,
                                      FunctionSignatureArguments *copy);

/**
 * @brief Uvolní název a parametry podpisu funkce.
 *
 * @param signature Podpis k uvolnění, samotná struktura se neuvolňuje
 */
void free_function_signature(FunctionSignature *signature);

/**
 * @brief Sestaví funkci.
 *
 * Klíčové slovo `def` je již spotřebováno. Pro hlavní funkci je spotřebováno
 * pouze `@main`, takže `def` se spotřebuje zde. Toto sestaví následující
 * části funkce:
 * - název
 * - parametry, pokud existují
 * - návratový typ, pokud existuje
 * - tělo, které je buď výraz na stejném řádku, nebo odsazený blok
 *
 * Podpis se také vloží do symbolové tabulky.
 *
 * @param self Parser
 * @param is_main Nenulová, pokud je funkce `@main`
 * @param ast_part Sestavená funkce, při úspěchu vlastněná volajícím kódem
 * @return 0 při úspěchu, jinak kód první nalezené chyby:
 * LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR, REDEFINED_SEMANTICS
 * nebo INTERNAL_ERROR
 */
int parse_function(Parser *self, int is_main, AstPart *ast_part);

/**
 * @brief Sestaví import.
 *
 * Akceptovány jsou obě následující formy:
 * - `import module_name`, který importuje modul, takže se na něj lze
 *   odkazovat jako na `module_name.something`
 * - `import module_name.*`, který importuje vše z modulu do oboru
 *
 * @param self Parser
 * @param ast_part Sestavený import, při úspěchu vlastněný volajícím kódem
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR
 * nebo INTERNAL_ERROR v případě chyby
 */
int parse_import(Parser *self, AstPart *ast_part);

/**
 * @brief Sestaví celý příkaz.
 *
 * To zahrnuje
 * - definici nebo přiřazení proměnné, pokud existuje
 * - výraz na pravé straně
 *
 * @param self Parser
 * @param statement_beginning Čím příkaz začíná, což je již spotřebováno
 * @param ast_part Sestavený příkaz, při úspěchu vlastněný volajícím kódem
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR
 * nebo INTERNAL_ERROR v případě chyby
 */
int parse_statement(Parser *self, StatementBeginning statement_beginning,
                    AstPart *ast_part);

/**
 * @brief Sestaví tělo funkce, if, else nebo smyčky while.
 *
 * Řádky se sestavují, dokud se odsazení nezmenší na `closing_indent`,
 * což je odsazení řádku, který tělo otevřel.
 *
 * @param self Parser
 * @param closing_indent Úroveň odsazení, která tělo ukončí
 * @param body Sestavené tělo, prázdné, pokud tělo nemá žádné řádky.
 * Při úspěchu je vlastněno volajícím kódem, při chybě je již uvolněno.
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR
 * nebo INTERNAL_ERROR v případě chyby
 */
int parse_body(Parser *self, short closing_indent, Ast *body);

/**
 * @brief Sestaví smyčku while.
 *
 * Klíčové slovo `while` je již spotřebováno. Toto sestaví podmínku až
 * po klíčové slovo `do` a tělo.
 *
 * @param self Parser
 * @param ast_part Sestavená smyčka, při úspěchu vlastněná volajícím kódem
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR
 * nebo INTERNAL_ERROR v případě chyby
 */
int parse_while(Parser *self, AstPart *ast_part);

/**
 * @brief Sestaví příkaz if.
 *
 * Klíčové slovo `if` je již spotřebováno. Toto sestaví podmínku až
 * po klíčové slovo `then`, tělo a větev else, pokud existuje.
 * `else` musí mít stejné odsazení jako `if`.
 *
 * @param self Parser
 * @param if_statement Sestavený příkaz if, při úspěchu vlastněný
 * volajícím kódem
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR
 * nebo INTERNAL_ERROR v případě chyby
 */
int parse_if(Parser *self, IfStatement *if_statement);

/**
 * @brief Sestaví výraz, např. `(1 + 3) * ((1 - 3) / (3 + 5)) * 10`,
 * do jednoho vnořeného ArithmeticPart.
 *
 * Operátory s číslem priority větším nebo rovným `precedence`
 * nejsou součástí výrazu, zůstávají pro volajícího.
 *
 * @param self Parser
 * @param precalculated_left_side Název identifikátoru, který je již
 * spotřebován a začíná výraz, nebo NULL, pokud výraz začíná
 * dalším tokenem
 * @param precedence Priorita operace, jejíž pravá strana se sestavuje,
 * nebo OPEN_PAREN_PRECEDENCE pro celý výraz
 * @param breaking_token_condition Vrátí nenulovou hodnotu pro token,
 * který výraz ukončí
 * @param arithmetic_part Sestavený výraz, při úspěchu vlastněný
 * volajícím kódem
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR
 * nebo INTERNAL_ERROR v případě chyby
 */
int parse_arithmetics(Parser *self, char *precalculated_left_side,
                      short precedence,
                      int (*breaking_token_condition)(Token *),
                      ArithmeticPart *arithmetic_part);

/**
 * @brief Očekává, že další token má zadaný typ.
 *
 * @param self Parser
 * @param type Očekávaný typ tokenu
 * @param token Spotřebovaný token, při úspěchu vlastněný volajícím kódem
 * @return 0, pokud token má daný typ, LEXICAL_ANALYSIS_ERROR při
 * lexikální chybě, SYNTACTIC_ANALYSIS_ERROR, pokud má jiný typ,
 * v takovém případě je token již uvolněn
 */
int expect_token(Parser *self, tType type, Token *token);

/**
 * @brief Očekává, že další token je zadaným klíčovým slovem.
 *
 * Toto je totéž jako expect_token(), ale pro klíčové slovo.
 *
 * @param self Parser
 * @param keyword Očekávané klíčové slovo
 * @param token Spotřebovaný token, při úspěchu vlastněný volajícím kódem
 * @return 0, pokud token je daným klíčovým slovem, LEXICAL_ANALYSIS_ERROR
 * při lexikální chybě, SYNTACTIC_ANALYSIS_ERROR, pokud je jiný token,
 * v takovém případě je token již uvolněn
 */
int expect_keyword(Parser *self, tKeyword keyword, Token *token);

/**
 * @brief Načte explicitní datový typ, tj. dvojtečku následovanou
 * datovým typem.
 *
 * Pokud další token není dvojtečka, není očekáván žádný datový typ
 * a nic se nespotřebuje.
 *
 * @param self Parser
 * @param data_type Datový typ, vlastněný volajícím kódem, který ho musí
 * uvolnit, nebo NULL, pokud explicitní datový typ neexistuje
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR
 * nebo INTERNAL_ERROR v případě chyby
 */
int read_data_type(Parser *self, DataType **data_type);

/**
 * @brief Převádí token na DataTypeWithValue.
 *
 * Otevírací závorka se převede na unit a spotřebuje zavírací závorku.
 *
 * @param self Parser
 * @param token Token k převodu
 * @param data_type Výsledný datový typ, který je třeba uvolnit pomocí
 * free_data_type_with_value()
 * @return 0 při úspěchu, SYNTACTIC_ANALYSIS_ERROR, pokud se token
 * nedá převést, INTERNAL_ERROR, pokud se nepodařilo alokovat paměť
 */
int data_type_with_value_from_token(Parser *self, const Token *token,
                                    DataTypeWithValue *data_type);

/**
 * @brief Uvolní hodnotu DataTypeWithValue.
 *
 * Pouze řetězcová hodnota je alokována v heapu, vše ostatní se
 * neuvolňuje.
 *
 * @param data_type Datový typ k uvolnění, samotná struktura se neuvolňuje
 */
void free_data_type_with_value(DataTypeWithValue *data_type);

/**
 * @brief Vytvoří VariableDataType s neznámou hodnotou z DataType.
 *
 * @param data_type Datový typ, nebo NULL
 * @param variable_data_type Výsledek, vlastněný volajícím kódem, NULL,
 * pokud je `data_type` NULL
 * @return 0 při úspěchu, INTERNAL_ERROR, pokud se nepodařilo alokovat paměť
 */
int create_unknown_variable_data_type(DataType *data_type,
                                      VariableDataType **variable_data_type);

/**
 * @brief Uvolní VariableDataType, včetně jeho hodnoty, pokud je známá.
 *
 * @param variable_data_type Datový typ k uvolnění, samotná struktura
 * se uvolňuje
 */
void free_variable_data_type(VariableDataType *variable_data_type);

/**
 * @brief Převádí token na ArithmeticPart.
 *
 * @param token Token k převodu
 * @param arithmetic_part Výsledný výraz, při úspěchu vlastněný
 * volajícím kódem
 * @return 0 při úspěchu, SYNTACTIC_ANALYSIS_ERROR, pokud se token
 * nedá převést, INTERNAL_ERROR, pokud se nepodařilo alokovat paměť
 */
int arithmetic_part_from_token(Token *token, ArithmeticPart *arithmetic_part);

#endif
