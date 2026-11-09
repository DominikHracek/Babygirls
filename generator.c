#include "generator.h"
#include <stdio.h>

int generate_code(Ast *ast) {
    printf(".IFJcode26\n"); //povinna hlavicka cileho jazyka IFJcode26
    for (int i = 0; i < ast->length; i++) {
        AstPart part = ast->parts[i];
        switch(part.tag){
            case Import:
                break;
            case Variable:
                printf("DEFVAR GF@%s\n", part.Variable.name);
                if (part.Variable.data_type != NULL && part.Variable.data_type->tag == Known) {
                    switch (part.Variable.data_type->Known.tag) {
                    
                        case DataTypeWithValue_Int:
                            printf("MOVE GF@%s int@%d\n", part.Variable.name, part.Variable.data_type->Known.Int.value);
                            break;
                            
                        case DataTypeWithValue_Double:
                            //pro desetinna c. chce IFJcode26 format %a (hexadec. float)
                            printf("MOVE GF@%s float@%a\n", part.Variable.name, part.Variable.data_type->Known.Double.value);
                            break;
                            
                        case DataTypeWithValue_String:
                            printf("MOVE GF@%s string@%s\n", part.Variable.name, part.Variable.data_type->Known.String.value);
                            break;
                            
                        case DataTypeWithValue_Unit:
                            //Unit prazdna hodnota, v IFJcode26 jako nil@nil
                            printf("MOVE GF@%s nil@nil\n", part.Variable.name);
                            break;
                    }
                }
                break;
            case Statement:
                break;
            case While:
                break;
            default:
                break;
    }
    }
    return 0;
}
