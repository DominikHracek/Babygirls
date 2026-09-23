// chyba v programu v rámci lexikální analýzy (chybná struktura aktuálního
// lexému, komentáře nebo odsazení).
#define LEXICAL_ANALYSIS_ERROR 1

// chyba v programu v rámci syntaktické analýzy (chybná syntaxe, chybějící
// prolog, nepovolená konstrukce nebo porušení struktury odsazených bloků).
#define SYNTACTIC_ANALYSIS_ERROR 2

// sémantická chyba – použití nedefinované funkce, proměnné nebo typu; chybějící
// funkce s anotací @main.
#define UNDEFINED_SEMANTICS 3

// sémantická chyba – nepovolená redefinice funkce, proměnné, typu.
#define REDEFINED_SEMANTICS 4

// sémantická chyba – nesprávný počet nebo typ argumentů při volání funkce,
// nepovolené parametry funkce s anotací @main.
#define INVALID_FUNCTION_ARGUMENTS 5

// sémantická chyba typové kompatibility nebo odvození typu ve výrazu,
// přiřazení, iniciali- zaci, návratové hodnotě či řídicí konstrukci.
#define INCOMPATIBLE_TYPES 6

// sémantická chyba – pokus o zápis do nemodifikovatelné proměnné nebo
// formálního pa- rametru funkce.
#define WRITE_TO_IMMUTABLE 7

// ostatní sémantické chyby (např. nepovolený return, nevyčerpávající match nebo
// nulový krok rozsahu).
#define OTHER_SEMANTIC_ERROR 10

// interní chyba překladače neovlivněná vstupním programem (např. chyba alokace
// paměti).
#define INTERNAL_ERROR 99
