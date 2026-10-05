#include "scanner.h"
#include "errors.h"
#include <ctype.h>

typedef enum {
    STATE_START,
    STATE_INTEGER,
    STATE_DOUBLE,
    STATE_EXP_START,
    STATE_EXP_SIGN,
    STATE_EXP_DIGITS,
    STATE_IDENTIFIER,
    STATE_STRING,
    STATE_STRING_ESC,
    STATE_BLOCK_STRING,
    STATE_DIVIDED,
    STATE_LESS,
    STATE_GREATER,
    STATE_EQUALS,
    STATE_BANG,
    STATE_LINE_COM,
    STATE_BLOCK_COM
} state;

//OSETRENI CTENI VSTUPU//////////////////////////////////////////////////////////////////

//LIFO zasobnik
static int line_cnt = 1;
static int pb[8]; // nastavim standardni pushback buffer na 8 znaku
static int pb_count = 0; // aktualni pocet znaku v pb

static int next_char(void){
    int c = (pb_count > 0) ? pb[--pb_count] : fgetc(stdin); //pokud neco je v pb vezmu odtamtud jinak z stdin
    if(c == '\n'){
        line_cnt++;
    }
    return c;
}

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

void add_char(Token *token, char c){
    if(token->length + 1 >= token->capacity){
        size_t new_cap = token->capacity * 2;
        char *tmp = realloc(token->value, new_cap * sizeof(char));
        if(tmp == NULL){
            free(token->value);
            fprintf(stderr, "Memory allocation failed\n");
            exit(INTERNAL_ERROR); //zase to stejny
        }
        token->value = tmp;
        token->capacity = new_cap;
    }
    token->value[token->length++] = c;
    token->value[token->length] = '\0';
}

void free_token(Token *token){
    free(token->value);
    token->value = NULL;
    token->length = 0;
    token->capacity = 0;
}

//kvuli komentaru, lespi nez uvolnit token kvuli pameti
static void reset_token(Token *token){
    token->length = 0;
    token->value[0] = '\0';
}
 //funkce kvuli vypsani a uvolneni
void lex_error(Token *token, int line){
    fprintf(stderr, "Lexical error on line %d\n", line);
    if(token){
        free_token(token);
    }
    exit(LEXICAL_ANALYSIS_ERROR);
}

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
    // rozsireni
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

//POMOCNE FUNKCE /////////////////////////////////////////////////////////////////////////////

// po _ v v int musi byt cislo, _ nepridavame
static void underscore_digit(Token *t){
    int n = next_char();
    if(!isdigit(n)) {
        lex_error(t, line_cnt); 
    }
    add_char(t, (char)n);
}

// po blokovem komentari s LF nesmi na radku nasledovat dalsi token
//pravidlo ze zadani
static void check_rest_of_line(Token *t){
    int c;
    while((c = next_char()) == ' ' || c == '\t' || c == '\r');
    if(c == '/'){
        int n = next_char();
        return_char(n);
        if(n == '/'){ 
            return_char(c); return; 
        }
        lex_error(t, line_cnt);
    }
    if(c == '\n' || c == EOF){ 
        return_char(c); return; 
    }
    lex_error(t, line_cnt);
}

//STAVOVY AUTOMAT////////////////////////////////////////////////////////////////////

static int first_next_token(Token *token){
    int c;
    int depth = 0;       // hloubka vnorenych blok kom
    int comment_lf = 0;  // jestli ma blok kom LF
    state current_state = STATE_START;

    init_token(token);

    while(1){
        c = next_char();

        switch(current_state){

        case STATE_START:
            if(c == ' ' || c == '\r' || c == '\t'){
                break;                                  // white space
            }
            token->line = line_cnt - (c == '\n');       // radek zacatku tokenu

            if(c == EOF){
                token->type = T_EOF;
                return 0;
            }
            else if(c == '\n'){
                token->type = T_LF;
                return 0;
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
                    current_state = STATE_STRING;
                } else {
                    int m = next_char();
                    if(m == '"'){
                        current_state = STATE_BLOCK_STRING;
                    } else {
                        return_char(m);               // "" = prazdny retezec
                        token->type = T_STRING;
                        return 0;
                    }
                }
            }
            else if(c == '+'){ 
                add_char(token, '+'); 
                token->type = T_PLUS;     
                return 0; 
            }
            else if(c == '-'){ 
                add_char(token, '-'); 
                token->type = T_MINUS;    
                return 0; 
            }
            else if(c == '*'){ 
                add_char(token, '*'); 
                token->type = T_MULTIPLY; 
                return 0; 
            }
            else if(c == '('){ 
                add_char(token, '('); 
                token->type = T_LEFT_PAREN;  
                return 0; 
            }
            else if(c == ')'){ 
                add_char(token, ')'); 
                token->type = T_RIGHT_PAREN; 
                return 0; 
            }
            else if(c == ','){ 
                add_char(token, ','); 
                token->type = T_COMMA;     
                return 0; 
            }
            else if(c == ';'){ 
                add_char(token, ';'); 
                token->type = T_SEMICOLON; 
                return 0; 
            }
            else if(c == ':'){ 
                add_char(token, ':'); 
                token->type = T_COLON;     
                return 0; 
            }
            else if(c == '@'){ 
                add_char(token, '@'); 
                token->type = T_AT;        
                return 0; 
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
            else{
                lex_error(token, line_cnt);             // neznamy znak
            }
            break;

//IDENTIFIKATOR///////////////////////////////////////////////////

        case STATE_IDENTIFIER:
            if(isalnum(c) || c == '_'){
                add_char(token, (char)c);
            }
            else{
                return_char(c);
                if(token->length == 1 && token->value[0] == '_')
                    lex_error(token, line_cnt);                // samotne _
                token->keyword = match_kw(token->value);
                token->type = (token->keyword != KW_0) ? T_KEY_WORD : T_IDENTIFIER;
                return 0;
            }
            break;

 //CISLA/////////////////////////////////////////////////////////////////

        case STATE_INTEGER:
            if(isdigit(c)){
                add_char(token, (char)c);
            }
            else if(c == '_'){
                underscore_digit(token);
            }
            else if(c == '.'){
                int n = next_char();
                if(!isdigit(n)){
                    lex_error(token, line_cnt); // po tecce musi byt cislo, nic jineho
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
                if(token->length > 1 && token->value[0] == '0')
                    lex_error(token, line_cnt);                // vedouci nula
                token->type = T_INTEGER;
                return 0;
            }
            break;

        case STATE_DOUBLE:
            if(isdigit(c)){
                add_char(token, (char)c);
            }
            else if(c == '_'){
                underscore_digit(token);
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
            else lex_error(token, line_cnt);
            break;

        case STATE_EXP_SIGN:
            if(isdigit(c)){
                add_char(token, (char)c);
                current_state = STATE_EXP_DIGITS;
            }
            else lex_error(token, line_cnt);
            break;

        case STATE_EXP_DIGITS:
            if(isdigit(c)){
                add_char(token, (char)c);
            }
            else if(c == '_'){
                underscore_digit(token);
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

//STRINGY//////////////////////////////////////////////////////////////////////////

        case STATE_STRING:
            if(c == '"'){
                token->type = T_STRING;
                return 0;
            }
            else if(c == '\\'){
                current_state = STATE_STRING_ESC;
            }
            else if(c == '\n' || c == EOF){
                lex_error(token, line_cnt);
            }
            else{
                add_char(token, (char)c);
            }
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
            }
            current_state = STATE_STRING;
            break;

        case STATE_BLOCK_STRING: //Víceřádkový řetězcový literál
            if(c == EOF){
                lex_error(token, line_cnt);
            }
            else if(c == '"'){
                int count = 1;
                int n;
                while((n = next_char()) == '"'){
                    count++; // budu pocitat uvozovky
                }
                return_char(n);
                if(count >= 3){
                    // uvozovky navic tam maji byt, poslední tri ukoncuji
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
                add_char(token, (char)c);       // doslova, vcetne \ a LF
            }
            break;

        //MAT. OPERATORY//////////////////////////////////////////////////////////////////////////////////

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
                add_char(token, '='); 
                token->type = T_LESS_EQUAL; 
                return 0; 
            }
            return_char(c); 
            token->type = T_LESS; 
            return 0;

        case STATE_GREATER:
            if(c == '='){ 
                add_char(token, '='); 
                token->type = T_GREATER_EQUAL; 
                return 0; 
            }
            return_char(c); 
            token->type = T_GREATER; 
            return 0;

        case STATE_EQUALS:
            if(c == '='){ 
                add_char(token, '='); 
                token->type = T_IS_EQUAL; 
                return 0; 
            }
            return_char(c); 
            token->type = T_EQUALS; 
            return 0;

        case STATE_BANG:
            if(c == '='){ 
                add_char(token, '='); 
                token->type = T_IS_NOT_EQUAL; 
                return 0; 
            }
            lex_error(token, line_cnt);   // !!!! ROZSIRENI BOOLTHEN
            break;

//KOMETNY///////////////////////////////////////////////////////////////////////////

        case STATE_LINE_COM:
            if(c == '\n'){
                return_char(c);                 // komentar == konec radku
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
                lex_error(token, line_cnt);     // neukonceny komentar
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
                            check_rest_of_line(token);
                            token->type = T_LF;      // chova se jako konec radku
                            return 0;
                        }
                        current_state = STATE_START; // chova se jako mezera
                    }
                } else return_char(n);
            }
            break;
        }
    }
}

//INDENT DEDENT/////////////////////////////////////////////////////////////////////////

#define MAX_INDENT 256
static int indent_stack[MAX_INDENT] = {0};
static int sp = 0;               // vrchol stacku
static int pending_dedent = 0;
static int paren_depth = 0;
static int at_line_start = 1;
static int last_was_lf = 1;      // 1 na zacatku => uvodni prazdne radky se zahodi

static void make(Token *t, tType type){
    init_token(t);
    t->type = type;
    t->line = line_cnt;
}

//pocet mezer, -1 prazdny radek/komentar (preskocen), -2 EOF
static int read_indent(void){
    int spaces = 0;
    int c;

    while((c = next_char()) == ' ' || c == '\t'){
        if(c == ' '){
            spaces++;
        }
        else if(c == '\t'){
            lex_error(NULL, line_cnt);        // tabulator v odsazeni
        } //anebo jeste proste to nebrat vubec 
    }       //ale mozna ...

    if(c == EOF){
        return -2;
    }
    if(c == '\n'){
        return -1;
    }

    if(c == '/'){
        int n = next_char();
        if(n == '/'){                              // radek jen s // komentarem
            while((c = next_char()) != '\n' && c != EOF);
            return (c == EOF) ? -2 : -1;
        }
        return_char(n);
    }
    return_char(c);

    return spaces;
}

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

int get_next_token(Token *token){
    if(pending_dedent > 0){
        pending_dedent--;
        make(token, T_DEDENT);
        return 0;
    }

    while(1){
        if(at_line_start && paren_depth == 0){
            int indent = read_indent();
            if(indent == -1) { //prazdny radek nebo jen s kom
                continue;
            }
            if(indent == -2){ //eof
                return finish_eof(token);
            }
            at_line_start = 0; //odsazeni hotovo, ctu ostat tkony

            if(indent > indent_stack[sp]){ //kdyz vic mezer nez na vrch. zasobnik
                if(sp + 1 >= MAX_INDENT) 
                {
                    lex_error(NULL, line_cnt);
                }
                indent_stack[++sp] = indent;//nva uroven zas.
                make(token, T_INDENT);
                return 0;
            }
            if(indent < indent_stack[sp]){ // opak logiky nahote
                while(sp > 0 && indent_stack[sp] > indent){
                    sp--; 
                    pending_dedent++; 
                }
                if(indent_stack[sp] != indent){ //musi sedet PRESNE
                    lex_error(NULL, line_cnt);
                }
                pending_dedent--;
                make(token, T_DEDENT);
                return 0;
            }
        }
        first_next_token(token); //nactu raw token

        switch(token->type){
            case T_EOF:
                free_token(token);
                return finish_eof(token);

            case T_LEFT_PAREN: // hloubky zavorek 
                paren_depth++;
                break;

            case T_RIGHT_PAREN:
                if(paren_depth > 0){
                    paren_depth--;
                }
                break;

            case T_LF: // lf se ignoruje v  zavorkach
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