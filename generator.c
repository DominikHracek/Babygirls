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

//rekurzivni funkce pro zpracovani vyrazu pres zasobnik
void generate_expression_stack(ArithmeticPart *part) {
    if (part == NULL) return;
    switch (part->tag) {
        case ArithmeticPart_Int:
            printf("PUSHS int@%d\n", part->Int.value);
            break;

        case ArithmeticPart_Double:
            printf("PUSHS float@%a\n", part->Double.value);
            break;

        case ArithmeticPart_Identifier:
            printf("PUSHS GF@%s\n", part->Identifier.name);
            break;

        case ArithmeticPart_FunctionCall:
            if (strcmp(part->FunctionCall.name, "print") == 0) { //kontrola zda vestavena funkce print
                for (int i = 0; i < part->FunctionCall.arguments.length; i++) {
                    FunctionArgument arg = part->FunctionCall.arguments.items[i];
                    if (arg.name != NULL) {
                        printf("WRITE GF@%s\n", arg.name); //argument je promenna (napr. print(x))
                    } 
                    else if (arg.data_type != NULL && arg.data_type->tag == Known) {
                        switch (arg.data_type->Known.tag) { //argument je prima hodnota (napr. print(5))
                            case DataTypeWithValue_Int:
                                printf("WRITE int@%d\n", arg.data_type->Known.Int.value);
                                break;

                            case DataTypeWithValue_Double:
                                printf("WRITE float@%a\n", arg.data_type->Known.Double.value);
                                break;

                            case DataTypeWithValue_String:
                                printf("WRITE string@");
                                print_string_escape(arg.data_type->Known.String.value);
                                printf("\n");
                                break;

                            case DataTypeWithValue_Unit:
                                printf("WRITE nil@nil\n");
                                break;
                        }
                    }
                }
                printf("PUSHS nil@nil\n"); //print nevraci nic (Unit), pro rovnovahu na zasobnik nil
            }

            else if (strcmp(part->FunctionCall.name, "readInt") == 0) {
                //nacte cele cislo od uzivatele do pomocne promenne
                printf("READ GF@%%tmp_read int\n");
                printf("PUSHS GF@%%tmp_read\n");
            } 

            else if (strcmp(part->FunctionCall.name, "readDouble") == 0) {
                printf("READ GF@%%tmp_read float\n");
                printf("PUSHS GF@%%tmp_read\n");
            } 

            else if (strcmp(part->FunctionCall.name, "readLine") == 0) {
                printf("READ GF@%%tmp_read string\n");
                printf("PUSHS GF@%%tmp_read\n");
            }
            break;

        case ArithmeticPart_Operation:
            generate_expression_stack(part->Operation.left_side);
            generate_expression_stack(part->Operation.right_side);
            switch (part->Operation.operation) {
                case Operation_Addition:     
                    printf("ADDS\n");
                    break;

                case Operation_Subtraction:     
                    printf("SUBS\n");
                    break;

                case Operation_Multiplication:     
                    printf("MULS\n");
                    break;

                case Operation_Division:     
                    printf("DIVS\n");
                    break;

                case Operation_Greater: 
                    printf("GTS\n");
                    break;

                case Operation_Less:    
                    printf("LTS\n");
                    break;

                case Operation_Equal:
                    printf("EQS\n");
                    break;

                case Operation_And:
                    printf("ANDS\n");
                    break;

                case Operation_Or:
                    printf("ORS\n");
                    break;

                case Operation_LessEqual:
                    //a <= b je opak a > b
                    printf("GTS\n");
                    printf("NOTS\n");
                    break;

                case Operation_GreaterEqual:
                    //a >= b je opak a < b
                    printf("LTS\n");
                    printf("NOTS\n");
                    break;

                default:
                    break;
    }
    break;
}
}

//pomocna funkce pro zpracovani prave strany (vyrazu) a jeji ulozeni do cile
void generate_arithmetic(ArithmeticPart expr, const char *target_var) {
    generate_expression_stack(&expr);
    printf("POPS GF@%s\n", target_var);
}

//funkce k prochazeni uzlu stromu
int generate_ast_nodes(Ast *ast) {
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
                if (part.Statement.left_side != NULL) {
                    generate_arithmetic(part.Statement.right_side, part.Statement.left_side->Variable.name);
                } else {
                    generate_expression_stack(&part.Statement.right_side);
                }
                break;

            case While: {
                static int while_counter = 0;
                int current_while = while_counter++;
                printf("DEFVAR GF@%%while_cond_%d\n", current_while); //zalozeni docasne var pro vysledek podminky tohohle konkretniho cyklu
                printf("LABEL while_start_%d\n", current_while);
                char cond_var[32];
                sprintf(cond_var, "%%while_cond_%d", current_while); //ulozeni vysledku do docasne promenne
                generate_arithmetic(part.While.condition->Arithmetic, cond_var);
                printf("JUMPIFEQ while_end_%d GF@%s bool@false\n", current_while, cond_var); //podm. skok na konec, kdyz podm. false
                generate_ast_nodes(&part.While.body); //rek. volani pro generovani tela cyklu
                printf("JUMP while_start_%d\n", current_while);
                printf("LABEL while_end_%d\n", current_while);
                break;
            }
            default:
                break;
        }
    }
    return 0;
}

int generate_code(Ast *ast) {
    printf(".IFJcode26\n");     //povinna hlavicka
    printf("DEFVAR GF@%%tmp_read\n"); //zalozeni pomocne promenne pro cteni z klavesnice
    return generate_ast_nodes(ast);
}
