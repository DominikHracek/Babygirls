/**
* @file scanner.c
* @author Veronika Černá <xcernav00>
* @brief Implementace lexikálního analyzátoru jazyka IFJ26.
* scanner je rozdělen do dvou fází: 
* first_next_token stavový automat který čte znaky a skládá tokeny
* get_next_token hlavní funkce, která obaluje výsledek stavového automatu a z odsazení vytváří tokeny
*/
#include "scanner.h"
#include "errors.h"
#include <ctype.h>

/** 
* @brief Stavy konečného automatu.
*/
typedef enum {
    STATE_START, ///< počáteční stav
    STATE_INTEGER, ///< číslice celočíselné části
    STATE_DOUBLE, ///< číslice desetinné části
    STATE_EXP_START, ///< přečteno e/E,
    STATE_EXP_SIGN, ///< přečteno znaménko exponentu
    STATE_EXP_DIGITS, ///< přečtená číslice v exponentu
    STATE_IDENTIFIER, ///< identifikátor/ klíčové slovo
    STATE_STRING_START, ///< začátek obyčejného řetězece "..."
    STATE_STRING_END,  ///< konec obyčejného řetězce
    STATE_STRING_ESC, ///< za zpětným lomítkem v řetězci
    STATE_BLOCK_STRING, ///< víceřádkový řetězec """..."""
    STATE_DIVIDED, ///< přečteno /
    STATE_LESS, ///< přečteno <
    STATE_GREATER, ///< přečteno > 
    STATE_EQUALS, ///< přečteno =
    STATE_BANG, ///< přečteno !
    STATE_LINE_COM, ///< řádkový komentář //
    STATE_BLOCK_COM, ///< blokový komentář
    STATE_PLUS,
    STATE_MINUS,
    STATE_MULTIPLY,
    STATE_LEFT_PAREN,
    STATE_RIGHT_PAREN,
    STATE_COMMA,
    STATE_SEMICOLON,
    STATE_COLON,
    STATE_AT,
    STATE_EOF,
    STATE_LF,
    STATE_LESS_EQUAL,
    STATE_GREATER_EQUAL,
    STATE_IS_EQUAL,
    STATE_IS_NOT_EQUAL,
    STATE_AMPERSAND,  ///< přečteno &
    STATE_AND,
    STATE_PIPE, ///< přečteno |
    STATE_OR

} state;

//OŠETŘENÍ ČTENÍ VSTUPU//////////////////////////////////////////////////////////////////

//LIFO zásobník
static int line_cnt = 1; ///< číslo akutálního řádku
static int pb[8]; ///< pushback buffer pro vrácené znaky
static int pb_count = 0; ///< aktuální počet znaků v pb

/**
* @brief Načtení dalšího znaku, nedříve z pushback buffer (pokud lze), poté ze stdin.
* Při načtení '\n' zvýší line_cnt.
* @return Načtený znak.
 */
static int next_char(void){
    int c = (pb_count > 0) ? pb[--pb_count] : fgetc(stdin); //pokud něco je v pb vezmu odtamtud jinak z stdin
    if(c == '\n'){
        line_cnt++;
    }
    return c;
}

/**
* @brief Vrátí znak zpět do pushback bufferu aby nebyl čten znovu next_char().
* EOF se nevrací. Při vráceni'\n' se line_cnt sníží. Více znaků se vrací opačně než byly čteny.
* @param c Vrácený znak.
*/
static void return_char(int c){
    if(c == EOF){
        return;
    }
    if(c == '\n'){
        line_cnt--;
    }
    if(pb_count < 8){
        pb[pb_count++] = c;
    }
}

//TOKENY A CHYBY////////////////////////////////////////////////////////

/** 
* @brief Inicializace tokenu, nastavení neutrálního typu, klíčového slova, prázdná value, kapacita 8.
* Při selhání alokace vypíše error a končí program.
* @param token Token k inicializaci.
*/
void init_token(Token *token){
    token->type = T_0;
    token->keyword = KW_0;
    token->line = 0;
    token->length = 0;
    token->capacity = 8;
    token->value = malloc(token->capacity * sizeof(char));
    if(token->value == NULL){
        fprintf(stderr, "Unable to initialize token\n");
        exit(INTERNAL_ERROR); 
    } 
    token->value[0] = '\0';
}

/**
* @brief Přidá znak na konec value, pokud není místo je zdvojnásobena kapacita.
* Při selhání alokace vypíše error a končí program.
* @param token Token do jehož value se přidává znak.
* @param c Přidávaný znak.
*/
void add_char(Token *token, char c){
    if(token->length + 1 >= token->capacity){
        size_t new_cap = token->capacity * 2;
        char *tmp = realloc(token->value, new_cap * sizeof(char));
        if(tmp == NULL){
            free(token->value);
            fprintf(stderr, "Memory allocation failed\n");
            exit(INTERNAL_ERROR);
        }
        token->value = tmp;
        token->capacity = new_cap;
    }
    token->value[token->length++] = c;
    token->value[token->length] = '\0';
}

/** 
* @brief Uvolnění paměti tokenu.
* @param Token k uvolnění.
*/
void free_token(Token *token){
    free(token->value);
    token->value = NULL;
    token->length = 0;
    token->capacity = 0;
}

/**
* @brief Vyprázdnění obsahu valu, ale ponechána alokovaná paměť.
*/
//kvůli komentářům, lepší než uvolnit token kvůli paměti
static void reset_token(Token *token){
    token->length = 0;
    token->value[0] = '\0';
}

/**
* @brief Výpis lexikální chyby na řádku X  na stderr, uvolnění tokenu (pokud je)
* a ukončení programu.
* @param token Token k uvolnění.
* @param line Číslo řádku na kterém nastala chyba.
*/
void lex_error(Token *token, int line){
    fprintf(stderr, "Lexical error on line %d\n", line);
    if(token){
        free_token(token);
    }
}

/**
* @brief Zjištění zda je nalezený identifikátor klíčovým slovem.
* @param str Text identifikátoru.
* @return Odpoidající KW_, pokud nejde o klíčové slovo zůstává KW_0.
*/
tKeyword match_kw(const char *str){
    if(strcmp(str, "def") == 0) return KW_def;
    if(strcmp(str, "do") == 0) return KW_do;
    if(strcmp(str, "Double") == 0) return KW_Double;
    if(strcmp(str, "else") == 0) return KW_else;
    if(strcmp(str, "if") == 0) return KW_if;
    if(strcmp(str, "import") == 0) return KW_import;
    if(strcmp(str, "Int") == 0) return KW_Int;
    if(strcmp(str, "return") == 0) return KW_return;
    if(strcmp(str, "String") == 0) return KW_String;
    if(strcmp(str, "then") == 0) return KW_then;
    if(strcmp(str, "Unit") == 0) return KW_Unit;
    if(strcmp(str, "val") == 0) return KW_val;
    if(strcmp(str, "var") == 0) return KW_var;
    if(strcmp(str, "while") == 0) return KW_while;
    // rozšíření
    if(strcmp(str, "Boolean") == 0) return KW_Boolean;
    if(strcmp(str, "case") == 0) return KW_case;
    if(strcmp(str, "class") == 0) return KW_class;
    if(strcmp(str, "extension") == 0) return KW_extension;
    if(strcmp(str, "for") == 0) return KW_for;
    if(strcmp(str, "List") == 0) return KW_List;
    if(strcmp(str, "match") == 0) return KW_match;
    if(strcmp(str, "type") == 0) return KW_type;
    return KW_0;
}

//POMOCNÉ FUNKCE /////////////////////////////////////////////////////////////////////////////

/**
* @brief Zpracování podtržítka uvnitř čísla.
* Po _ musí následovat číslice, jinak nastává lexikální chyba. Podržítko do value nepřidáváme. 
* @param t Rozpracovaný token.
*/
static int underscore_digit(Token *t){
    int n = next_char();
    if(!isdigit(n)) {
        lex_error(t, line_cnt);
        return 1; 
    }
    add_char(t, (char)n);
    return 0;
}

/**
* @brief Kontrola, co následuje za vieřádkovým blokovým komentářem.
* Mohou následovat jen bílé znaky, konec řádku/souboru, řádkový komentář.
* @param t Rozpracovaný token.
*/
static int check_rest_of_line(Token *t){
    int c;
    while((c = next_char()) == ' ' || c == '\t');
    if(c == '/'){
        int n = next_char();
        return_char(n);
        if(n == '/'){ 
            return_char(c); 
            return 0; 
        }
        lex_error(t, line_cnt);
        return 1;
    }
    if(c == '\n' || c == EOF){ 
        return_char(c); 
        return 0; 
    }
    lex_error(t, line_cnt);
    return 1;
}

//STAVOVÝ AUTOMAT////////////////////////////////////////////////////////////////////

/**
* @brief Nízkourovňový scanner: přečtení jednoho tokenu ze vstupu.
* Konečný automat přeskakuje bílé znaky a komentáře, rozpozná identifikátory popř. klíčová slova, čísla, řetězce a operaorty.
* Neřeší odsazení.
* @param token Naplněný token, který je zde inicializován.
* @return Vždy 0 při bezchybném proběhnutí, 1 pokud nastane lexikalní chyba.
*/
static int first_next_token(Token *token){
    int c;
    int depth = 0;       // hloubka vnořených blok kom
    int comment_lf = 0;  // jestli má blok kom LF
    state current_state = STATE_START;

    init_token(token);

    while(1){
        c = next_char();

        switch(current_state){

        case STATE_START:
            if(c == ' ' || c == '\t'){
                break;                                  // bílý znak
            }
            token->line = line_cnt - (c == '\n');       // řádek začátku tokenu

            if(c == EOF){
                current_state = STATE_EOF;
            }
            else if(c == '\n'){
                current_state = STATE_LF;
            }
            else if(isdigit(c)){
                add_char(token, (char)c);
                current_state = STATE_INTEGER;
            }
            else if(c == '.'){
                int n = next_char();
                if(isdigit(n)){
                    add_char(token, '.');
                    add_char(token, (char)n);
                    current_state = STATE_DOUBLE;
                } else {
                    return_char(n);
                    add_char(token,c);
                    token->type = T_DOT;
                    return 0;
                }
            }
            else if(isalpha(c) || c == '_'){
                add_char(token, (char)c);
                current_state = STATE_IDENTIFIER;
            }
            else if(c == '"'){
                int n = next_char();
                if(n != '"'){
                    return_char(n);
                    current_state = STATE_STRING_START;
                } else {
                    int m = next_char();
                    if(m == '"'){
                        current_state = STATE_BLOCK_STRING;
                    } else {
                        return_char(m);               // "" = prázdný řetězec
                        token->type = T_STRING;
                        return 0;
                    }
                }
            }
            else if(c == '+'){ 
                current_state = STATE_PLUS;
            }
            else if(c == '-'){ 
                current_state = STATE_MINUS;
            }
            else if(c == '*'){ 
                current_state = STATE_MULTIPLY; 
            }
            else if(c == '('){ 
                current_state = STATE_LEFT_PAREN;
            }
            else if(c == ')'){ 
                current_state = STATE_RIGHT_PAREN;
            }
            else if(c == ','){ 
                current_state = STATE_COMMA; 
            }
            else if(c == ';'){ 
                current_state = STATE_SEMICOLON; 
            }
            else if(c == ':'){ 
                current_state = STATE_COLON; 
            }
            else if(c == '@'){ 
                current_state = STATE_AT;
            }
            else if(c == '/'){
                add_char(token, '/'); 
                current_state = STATE_DIVIDED; 
            }
            else if(c == '<'){ 
                add_char(token, '<'); 
                current_state = STATE_LESS; 
            }
            else if(c == '>'){ 
                add_char(token, '>'); 
                current_state = STATE_GREATER; 
            }
            else if(c == '='){ 
                add_char(token, '='); 
                current_state = STATE_EQUALS; 
            }
            else if(c == '!'){ 
                add_char(token, '!'); 
                current_state = STATE_BANG; 
            }
            //zase kvůli rozšíření boolthen
            else if(c == '&'){
                add_char(token, '&');
                current_state = STATE_AMPERSAND;
            }
            else if(c == '|' ){
                add_char(token, '|');
                current_state = STATE_PIPE;
            }
            else{
                lex_error(token, line_cnt);             // neznámý znak
                return 1;
            }
            
            break;

//IDENTIFIKÁTOR///////////////////////////////////////////////////

        case STATE_IDENTIFIER:
            if(isalnum(c) || c == '_'){
                add_char(token, (char)c);
            }
            else{
                return_char(c);
                if(token->length == 1 && token->value[0] == '_'){
                    lex_error(token, line_cnt);                // samotné _
                    return 1;
                }
                token->keyword = match_kw(token->value);
                token->type = (token->keyword != KW_0) ? T_KEY_WORD : T_IDENTIFIER;
                return 0;
            }
            break;

//ČÍSLA/////////////////////////////////////////////////////////////////

        case STATE_INTEGER:
            if(isdigit(c)){
                add_char(token, (char)c);
            }
            else if(c == '_'){
                if(underscore_digit(token)){
                    return 1;
                }
            }
            else if(c == '.'){
                int n = next_char();
                if(!isdigit(n)){
                    lex_error(token, line_cnt); // po tečce musí být číslo, nic jiného
                    return 1;
                } 
                add_char(token, '.');
                add_char(token, (char)n);
                current_state = STATE_DOUBLE;
            }
            else if(c == 'e' || c == 'E'){
                add_char(token, (char)c);
                current_state = STATE_EXP_START;
            }
            else{
                return_char(c);
                if(token->length > 1 && token->value[0] == '0'){
                    lex_error(token, line_cnt);                // vedoucí nula
                    return 1;
                }
                    token->type = T_INTEGER;
                return 0;
            }
            break;

        case STATE_DOUBLE:
            if(isdigit(c)){
                add_char(token, (char)c);
            }
            else if(c == '_'){
                if(underscore_digit(token)){
                    return 1;
                }
            }
            else if(c == 'e' || c == 'E'){
                add_char(token, (char)c);
                current_state = STATE_EXP_START;
            }
            else if(c == 'd' || c == 'D'){
                int n = next_char();
                return_char(n);
                token->type = T_DOUBLE;
                return 0;
            }
            else{
                return_char(c);
                token->type = T_DOUBLE;
                return 0;
            }
            break;

        case STATE_EXP_START:
            if(c == '+' || c == '-'){
                add_char(token, (char)c);
                current_state = STATE_EXP_SIGN;
            }
            else if(isdigit(c)){
                add_char(token, (char)c);
                current_state = STATE_EXP_DIGITS;
            }
            else{
                lex_error(token, line_cnt);
                return 1;
            }
            break;

        case STATE_EXP_SIGN:
            if(isdigit(c)){
                add_char(token, (char)c);
                current_state = STATE_EXP_DIGITS;
            }
            else {
                lex_error(token, line_cnt);
                return 1;
            }
            break;

        case STATE_EXP_DIGITS:
            if(isdigit(c)){
                add_char(token, (char)c);
            }
            else if(c == '_'){
                if(underscore_digit(token)){
                    return 1;
                }
            }
            else if(c == 'd' || c == 'D'){
                int n = next_char();
                return_char(n);
                token->type = T_DOUBLE;
                return 0;
            }
            else{
                return_char(c);
                token->type = T_DOUBLE;
                return 0;
            }
            break;

//ŘETĚZCE//////////////////////////////////////////////////////////////////////////

        case STATE_STRING_START:
            if(c == '"'){
                current_state = STATE_STRING_END;
            }
            else if(c == '\\'){
                current_state = STATE_STRING_ESC;
            }
            else if(c == '\n' || c == EOF){
                lex_error(token, line_cnt);
                return 1;
            }
            else{
                add_char(token, (char)c);
            }
            break;

        case STATE_STRING_END:
            return_char(c);
            token->type = T_STRING;
            return 0;
            break;

        case STATE_STRING_ESC:
            if(c == 'n'){
                add_char(token, '\n');
            }       
            else if(c == 'r'){
                add_char(token, '\r');
            }
            else if(c == 't'){  
                add_char(token, '\t');
            }
            else if(c == '\\'){
                add_char(token, '\\');
            }
            else if(c == '"'){
                add_char(token, '"');
            }
            else{
                lex_error(token, line_cnt);
                return 1;
            }
            current_state = STATE_STRING_START;
            break;

        case STATE_BLOCK_STRING: //Víceřádkový řetězcový literál
            if(c == EOF){
                lex_error(token, line_cnt);
                return 1;
            }
            else if(c == '"'){
                int count = 1;
                int n;
                while((n = next_char()) == '"'){
                    count++; // budu počítat uvozovky
                }
                return_char(n);
                if(count >= 3){
                    // uvozovky navíc tam mají být, poslední tři ukončují
                    for(int i = 0; i < count - 3; i++){
                        add_char(token, '"');
                    }
                    token->type = T_STRING;
                    return 0;
                }
                for(int i = 0; i < count; i++){ 
                    add_char(token, '"');
                }
            }
            else{
                add_char(token, (char)c);       // doslova, včetně \ a LF
            }
            break;

 //MAT. OPERÁTORY//////////////////////////////////////////////////////////////////////////////////

        case STATE_DIVIDED:
            if(c == '/'){
                reset_token(token);
                current_state = STATE_LINE_COM;
            }
            else if(c == '*'){
                reset_token(token);
                depth = 1;
                comment_lf = 0;
                current_state = STATE_BLOCK_COM;
            }
            else{
                return_char(c);
                token->type = T_DIVIDED;
                return 0;
            }
            break;

        case STATE_LESS:
            if(c == '='){ 
                current_state = STATE_LESS_EQUAL; 
            }
            else{
                return_char(c); 
                token->type = T_LESS; 
                return 0;
            }
            break;

        case STATE_GREATER:
            if(c == '='){ 
                current_state = STATE_GREATER_EQUAL;
            }
            else{
                return_char(c); 
                token->type = T_GREATER; 
                return 0;
            }
            break;

        case STATE_EQUALS:
            if(c == '='){ 
                current_state = STATE_IS_EQUAL;
            }
            else{
                return_char(c); 
                token->type = T_EQUALS; 
                return 0;
            }
            break;

        //TOHLE CELÉ KVŮLI ROZIŘENÍ BOOLTHEN
        case STATE_BANG:
            if(c == '='){ 
                current_state = STATE_IS_NOT_EQUAL;
            }
            //token->type = T_BANG;
            //return 0;
            else{
                lex_error(token, line_cnt);   // !!!! ROZŠÍŘENÍ BOOLTHEN
            return 1;
            }
            break;
        

//KOMETÁŘE///////////////////////////////////////////////////////////////////////////

        case STATE_LINE_COM:
            if(c == '\n'){
                return_char(c);                 // komentář == konec řádku
                reset_token(token);
                current_state = STATE_START;
            }
            else if(c == EOF){
                token->line = line_cnt;
                token->type = T_EOF;
                return 0;
            }
            break;

        case STATE_BLOCK_COM:
            if(c == EOF){
                lex_error(token, line_cnt);     // neukončený komentář
                return 1;
            }
            else if(c == '\n'){
                comment_lf = 1;
            }
            else if(c == '/'){
                int n = next_char();
                if(n == '*'){
                    depth++;
                } 
                else{
                    return_char(n);
                }
            }
            else if(c == '*'){
                int n = next_char();
                if(n == '/'){
                    if(--depth == 0){
                        reset_token(token);
                        if(comment_lf){
                            if(check_rest_of_line(token)){
                                return 1;
                            }
                            token->type = T_LF;      // chová se jako konec řádku
                            return 0;
                        }
                        current_state = STATE_START; // chová se jako mezera
                    }
                } else return_char(n);
            }
            break;

            case STATE_EOF:
                return_char(c);
                token->type = T_EOF;
                return 0;
                break;
            
            case STATE_LF:
                return_char(c);
                token->type = T_LF;
                return 0;
                break;
                

            case STATE_PLUS:
                return_char(c);
                add_char(token, '+'); 
                token->type = T_PLUS;     
                return 0; 
                break;

            case STATE_MINUS:
                return_char(c);
                add_char(token, '-'); 
                token->type = T_MINUS;    
                return 0; 
                break;

            case STATE_MULTIPLY:
                return_char(c);
                add_char(token, '*'); 
                token->type = T_MULTIPLY; 
                return 0; 
                break;
                
            case STATE_LEFT_PAREN:
                return_char(c);
                add_char(token, '('); 
                token->type = T_LEFT_PAREN;  
                return 0;
                break;

            case STATE_RIGHT_PAREN:
                return_char(c);
                add_char(token, ')'); 
                token->type = T_RIGHT_PAREN; 
                return 0;
                break; 

            case STATE_COMMA:
                return_char(c);
                add_char(token, ','); 
                token->type = T_COMMA;     
                return 0;
                break;

            case STATE_SEMICOLON:
                return_char(c);
                add_char(token, ';'); 
                token->type = T_SEMICOLON; 
                return 0;
                break;

            case STATE_COLON:
                return_char(c);
                add_char(token, ':'); 
                token->type = T_COLON;     
                return 0; 
                break;

            case STATE_AT:
                return_char(c);
                add_char(token, '@'); 
                token->type = T_AT;        
                return 0;
                break;
                
            case STATE_LESS_EQUAL:
                return_char(c);
                add_char(token, '='); 
                token->type = T_LESS_EQUAL; 
                return 0; 
                break;
                
            case STATE_GREATER_EQUAL:
                return_char(c);
                add_char(token, '='); 
                token->type = T_GREATER_EQUAL; 
                return 0;
                break;
                
            case STATE_IS_EQUAL:
                return_char(c);
                add_char(token, '='); 
                token->type = T_IS_EQUAL; 
                return 0;
            
            case STATE_IS_NOT_EQUAL:
                return_char(c);
                add_char(token, '='); 
                token->type = T_IS_NOT_EQUAL; 
                return 0; 
                break;

            case STATE_AMPERSAND:
                if(c =='&'){
                    current_state = STATE_AND;
                }
                else{
                    lex_error(token, line_cnt);
                    return 1;
                }
                break;
            
            case STATE_AND:
                return_char(c);
                add_char(token, '&');
                token->type = T_AND;
                return 0;
                break;

            case STATE_PIPE:
                if(c == '|'){
                    current_state = STATE_OR;
                }
                else{
                    lex_error(token, line_cnt);
                    return 1;
                }
                break;
            
            case STATE_OR:
                return_char(c);
                add_char(token, '|');
                token->type = T_OR;
                return 0;
                break;
        }           
    }
}

//INDENT DEDENT/////////////////////////////////////////////////////////////////////////

#define MAX_INDENT 256 ///< maximální hloubka zanoření bloku
static int indent_stack[MAX_INDENT] = {0}; ///< index vrcholu indent_stack
static int sp = 0;               ///< index vrcholu indent_stack
static int pending_dedent = 0; ///< kolik T_DEDENT je potřeba vrátit
static int paren_depth = 0; ///< hloubka otevřených závorek (ignoruje se uvnitř LF)
static int at_line_start = 1; ///< 1 = další token je na začátku logického řádku
static int last_was_lf = 1;    ///< 1 = poslední vrácený token byl T_LF; na začátku 1 => úvodní prázdné řádky se zahodí

/**
* @brief Vyrobení tokenu, který není přímo ve vstupu.
* @param t Token, který je zde inicializován.
* @param type Typ vytvořeného tokenu.
*/
static void make(Token *t, tType type){
    init_token(t);
    t->type = type;
    t->line = line_cnt;
}

/**
* @brief Přečtení odsazení na začátku řádku.
* Spočítání mezer, prázdné řádky/ řádky pouze s komentářem přeskakujeme.
* První znak který není mezera vrátí zpět do vstupu.
* @return Počet mezer, -1 pro prázdný řádek, -2 pro konec souboru.
*/
static int read_indent(void){
    int spaces = 0;
    int c;

    while((c = next_char()) == ' ' || c == '\t'){
        if(c == ' '){
            spaces++;
        }
        else if(c == '\t'){
            lex_error(NULL, line_cnt);        // tabulátor v odsazení
            return -3;
        }
    }      

    if(c == EOF){
        return -2;
    }
    if(c == '\n'){
        return -1;
    }

    if(c == '/'){
        int n = next_char();
        if(n == '/'){                              // řádek jen s // komentářem
            while((c = next_char()) != '\n' && c != EOF);
            return (c == EOF) ? -2 : -1;
        }
        return_char(n);
    }
    return_char(c);

    return spaces;
}

/**
* @brief Zpracování konce souboru.
* Každé volání vrátí jeden token v pořadí T_LF (pokud poslední řádek nekončil novým řádkem),
* T_DEDENT, T_EOF .
* @param token Vrácený token.
* @return Vždy 0.
*/
static int finish_eof(Token *token){
    if(!last_was_lf){
        last_was_lf = 1;
        make(token, T_LF);
        return 0;
    }
    if(sp > 0){ 
        pending_dedent = sp; 
        sp = 0; 
    }
    if(pending_dedent > 0){
        pending_dedent--;
        make(token, T_DEDENT);
        return 0;
    }
    make(token, T_EOF);
    return 0;
}

/**
* @brief Načtení dalšího tokenu ze stdin.
* Nad surový token z first_next_token() přidává I_INDENT/T_DEDENT,
* podle změny odsazení na začátku logického řádku.
* Slučování více T_LF za sebou do jednoho, ignorování T_LF uvnitř závorek, 
* na konci souboru T_LF, potřebné T_DEDENT a nakonec T_EOF.
* Tabulátor, úroveň, která není na zásobníku jsou lexikální chyba.
* @param token Token Naplněný token, který musí volající uvolnit pomocí free token.
* @return Vždy 0 při bezchybném načtení tokenu, 1 pokud nastane lexikální chyba.
*/
int get_next_token(Token *token){
    if(pending_dedent > 0){
        pending_dedent--;
        make(token, T_DEDENT);
        return 0;
    }

    while(1){
        if(at_line_start && paren_depth == 0){
            int indent = read_indent();
            if(indent == -3){
                return 1;
                }
            if(indent == -1) { //prázdný řádek nebo jen s komenáři
                continue;
            }
            if(indent == -2){ // EOF
                return finish_eof(token);
            }
            at_line_start = 0; //odsazení hotovo, čtu ostat tkony

            if(indent > indent_stack[sp]){ //když víc mezer než na vrch. zásobník
                if(sp + 1 >= MAX_INDENT) 
                {
                    lex_error(NULL, line_cnt);
                    return 1;
                }
                indent_stack[++sp] = indent;//nová úroveň
                make(token, T_INDENT);
                return 0;
            }
            if(indent < indent_stack[sp]){ // opak logiky nahoře
                while(sp > 0 && indent_stack[sp] > indent){
                    sp--; 
                    pending_dedent++; 
                }
                if(indent_stack[sp] != indent){ //musí sedět PŘESNĚ
                    lex_error(NULL, line_cnt);
                    return 1;
                }
                pending_dedent--;
                make(token, T_DEDENT);
                return 0;
            }
        }
        if(first_next_token(token) ==1){ //načtu raw token
            return 1;
        }
        switch(token->type){
            case T_EOF:
                free_token(token);
                return finish_eof(token);

            case T_LEFT_PAREN: // hloubky závorek 
                paren_depth++;
                break;

            case T_RIGHT_PAREN:
                if(paren_depth > 0){
                    paren_depth--;
                }
                break;

            case T_LF: // lf se ignoruje v  závorkách
                if(paren_depth > 0 || last_was_lf){
                    free_token(token);
                    continue;
                }
                last_was_lf = 1;
                at_line_start = 1;
                return 0;

            default:
                break;
        }
        last_was_lf = 0;
        return 0;
    }
}