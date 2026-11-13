#include "debug.h"
#include "parser.h"
#include "generator.h" 

int main(void) {
    Parser parser;
    if (init_parser(&parser) != 0) {
        return 1;
    }
    int status = parse(&parser);
    if (status == 0) {
        Ast *ast = &parser.ast;
        generate_code(ast); 
    } else {
        printf("Error!\n");
    }
    free_parser(&parser);
    return status;
}
