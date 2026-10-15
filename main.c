#include "parser.h"

int main(void) {
    Parser parser;
    if (init_parser(&parser) != 0) {
        return 1;
    }
    Ast ast;
    int status = parse(&parser, &ast);
    free_parser(&parser);
    return status;
}
