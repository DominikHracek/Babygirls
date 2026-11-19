#include "parser.h"
#include "semantic.h"

int main(void) {
    Parser parser;
    if (init_parser(&parser) != 0) {
        return 1;
    }
    int status = parse(&parser);
    if (status == 0) {
        Ast *ast = &parser.ast;
        status = semantic_parse(&parser);
    }
    free_parser(&parser);
    return status;
}
