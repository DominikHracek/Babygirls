#include "parser.h"

int main(void) {
    Parser parser;
    if (init_parser(&parser) != 0) {
        return 1;
    }
    int status = parse(&parser);
    free_parser(&parser);
    return status;
}
