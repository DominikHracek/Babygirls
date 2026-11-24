#include "generator.h"
#include "parser.h"
int main(void) {
    Parser parser;
    if (init_parser(&parser) != 0) {
        return 1;
    }
    int status = parse(&parser);

    if (status == 0) {
        Ast *ast = &parser.ast;
        generate_code(ast);
    }
    free_parser(&parser);
    return status;
}
