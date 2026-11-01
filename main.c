#include "scanner.h"
#include "errors.h"

int main(void){
    Token t;

    if(get_next_token(&t) == 1){
        exit(LEXICAL_ANALYSIS_ERROR);
    }
    while(t.type != T_EOF){
        printf("line %d type %d KW %d [%s]\n", t.line, t.type, t.keyword, t.value);
        free_token(&t); //po tom co si ho zpracujes ho musis uvolnit
        if(get_next_token(&t) == 1){
        exit(LEXICAL_ANALYSIS_ERROR);
        }
    }
    free_token(&t);
    return 0;
}