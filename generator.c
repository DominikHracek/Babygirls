#include "generator.h"
#include <stdio.h>

int generate_code(Ast *ast) {
    printf(".IFJcode26\n"); //povinna hlavicka cileho jazyka IFJcode26
    for (int i = 0; i < ast->length; i++) {
        AstPart part = ast->parts[i];
    }
    return 0;
}
