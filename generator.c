#include "generator.h"
#include <stdio.h>
#include "hashtable.h"

//pomocna funkce pro vypis retezce
void print_string_escape(const char *str) {
    if (str == NULL) return;
    
    for (int i = 0; str[i] != '\0'; i++) {
        unsigned char c = (unsigned char)str[i];
        if (c <= 32 || c == 35 || c == 92) { //0 az 32 (bile znaky vct. mezery), 35 (mrizka) a 92 (zpetne lomitko)
            printf("\\%03d", c);
        }
        else 
            putchar(c);
    }
}

// Pomocna funkce pro zpracovani prave strany (vyrazu) a jeji ulozeni do cile
void generate_arithmetic(ArithmeticPart expr, const char *target_var) {
    switch(expr.tag){
        case ArithmeticPart_Int:
            printf("MOVE GF@%s int@%d\n", target_var, expr.Int.value);
            break;
        case ArithmeticPart_Double:
            printf("MOVE GF@%s float@%a\n", target_var, expr.Double.value);
            break;
        case ArithmeticPart_Identifier: //kdyz do promemnne priradime jinou promennou
        printf("MOVE GF@%s GF@%s\n", target_var, expr.Identifier.name);            
            break;
    }
}

int generate_code(Ast *ast) {
    printf(".IFJcode26\n"); //povinna hlavicka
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
                            printf("MOVE GF@%s string@", part.Variable.name);
                            print_string_escape(part.Variable.data_type->Known.String.value);
                            printf("\n");
                            break;
                            
                        case DataTypeWithValue_Unit:
                            //Unit prazdna hodnota, v IFJcode26 jako nil@nil
                            printf("MOVE GF@%s nil@nil\n", part.Variable.name);
                            break;
                    }
                }
                break;
            case Statement:
                generate_arithmetic(part.Statement.right_side, part.Statement.left_side->name);
                break;
            case While:
                break;
            default:
                break;
    }
    }
    return 0;
}
