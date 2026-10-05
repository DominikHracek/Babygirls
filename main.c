#include "scanner.h"

int main(void){
    Token t;
    get_next_token(&t);
    while(t.type != T_EOF){
        printf("line %d type %d KW %d [%s]\n", t.line, t.type, t.keyword, t.value);
        free_token(&t); //po tom co si ho zpracujes ho musis uvolnit
        get_next_token(&t);
    }
    free_token(&t);
    return 0;
}