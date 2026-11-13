#include "generator.h"
#include <stdio.h>
#include "hashtable.h"
#include <string.h>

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
        
        case ArithmeticPart_Unit:
            printf("PUSHS nil@nil\n");
            break;

        case ArithmeticPart_Identifier:
            printf("PUSHS GF@%s\n", part->Identifier.name);
            break;

        case ArithmeticPart_FunctionCall:
            if (strcmp(part->FunctionCall.name, "print") == 0) { //kontrola zda vestavena funkce print
                for (int i = 0; i < part->FunctionCall.arguments.length; i++) {
                    FunctionArgument arg = part->FunctionCall.arguments.items[i];
                    if (arg.name != NULL) {
                        //dynamicka typova kontrola promenne pro tisk Unit
                        static int print_var_cnt = 0;
                        int cur_pv = print_var_cnt++;
                        printf("TYPE GF@%%tmp_cmp GF@%s\n", arg.name);
                        printf("JUMPIFNEQ print_not_nil_%d GF@%%tmp_cmp string@nil\n", cur_pv);
                        printf("WRITE string@()\n"); //kdyz je to nil (Unit), vypise ()
                        printf("JUMP print_end_%d\n", cur_pv);
                        printf("LABEL print_not_nil_%d\n", cur_pv);
                        printf("WRITE GF@%s\n", arg.name); //jinak normalni vypis
                        printf("LABEL print_end_%d\n", cur_pv);
                    }
                    else if (arg.data_type != NULL && arg.data_type->tag == FunctionArgumentDataType_VariableValue) {
                        VariableValue *vv = arg.data_type->VariableValue;
                        if (vv != NULL && vv->tag == Known) {
                            switch (vv->Known.tag) { //argument je prima hodnota (napr. print(5))
                                case DataTypeWithValue_Int:
                                    printf("WRITE int@%d\n", vv->Known.Int.value);
                                    break;

                                case DataTypeWithValue_Double:
                                    printf("WRITE float@%a\n", vv->Known.Double.value);
                                    break;

                                case DataTypeWithValue_String:
                                    printf("WRITE string@");
                                    print_string_escape(vv->Known.String.value);
                                    printf("\n");
                                    break;

                                case DataTypeWithValue_Unit:
                                    printf("WRITE string@()\n");
                                    break;
                            }
                        }
                    }
                }
                printf("PUSHS nil@nil\n"); 
            }

            else if (strcmp(part->FunctionCall.name, "readInt") == 0) {
                //nacte cele cislo od uzivatele do pomocne promenne
                static int r_cnt = 0; int cur_r = r_cnt++;
                printf("READ GF@%%tmp_read int\n");
                printf("TYPE GF@%%tmp_cmp GF@%%tmp_read\n");
                printf("JUMPIFNEQ read_ok_i_%d GF@%%tmp_cmp string@nil\n", cur_r);
                printf("MOVE GF@%%tmp_read int@0\n");
                printf("LABEL read_ok_i_%d\n", cur_r);
                printf("PUSHS GF@%%tmp_read\n");
            }

            else if (strcmp(part->FunctionCall.name, "readDouble") == 0) {
                static int r_cnt = 0; int cur_r = r_cnt++;
                printf("READ GF@%%tmp_read float\n");
                printf("TYPE GF@%%tmp_cmp GF@%%tmp_read\n");
                printf("JUMPIFNEQ read_ok_d_%d GF@%%tmp_cmp string@nil\n", cur_r);
                printf("MOVE GF@%%tmp_read float@%a\n", 0.0); // Pri chybe vrati 0.0
                printf("LABEL read_ok_d_%d\n", cur_r);
                printf("PUSHS GF@%%tmp_read\n");
            } 

            else if (strcmp(part->FunctionCall.name, "readLine") == 0) {
                static int r_cnt = 0; int cur_r = r_cnt++;
                printf("READ GF@%%tmp_read string\n");
                printf("TYPE GF@%%tmp_cmp GF@%%tmp_read\n");
                printf("JUMPIFNEQ read_ok_s_%d GF@%%tmp_cmp string@nil\n", cur_r);
                printf("MOVE GF@%%tmp_read string@\n"); //pri chybe vrati prazdny retezec
                printf("LABEL read_ok_s_%d\n", cur_r);
                printf("PUSHS GF@%%tmp_read\n");
            }

            else if (strcmp(part->FunctionCall.name, "strLength") == 0) {
                FunctionArgument arg = part->FunctionCall.arguments.items[0];
                if (arg.name != NULL) {
                    printf("STRLEN GF@%%tmp_result GF@%s\n", arg.name);
                } else {
                    VariableValue *vv = arg.data_type->VariableValue;
                    printf("STRLEN GF@%%tmp_result string@");
                    print_string_escape(vv->Known.String.value);
                    printf("\n");
                }
            }

            else if (strcmp(part->FunctionCall.name, "chr") == 0) {
                FunctionArgument arg = part->FunctionCall.arguments.items[0];
                if (arg.name != NULL) {
                    printf("INT2CHAR GF@%%tmp_result GF@%s\n", arg.name);
                } else {
                    VariableValue *vv = arg.data_type->VariableValue;
                    printf("INT2CHAR GF@%%tmp_result int@%d\n", vv->Known.Int.value);
                }
                printf("PUSHS GF@%%tmp_result\n");
            } 
            else if (strcmp(part->FunctionCall.name, "ord") == 0) { // KOMPLETNE PREPSANY BEZPECNY BLOK
                static int ord_counter = 0;
                int current_ord = ord_counter++;
                
                FunctionArgument arg1 = part->FunctionCall.arguments.items[0];
                FunctionArgument arg2 = part->FunctionCall.arguments.items[1];
                
                if (arg1.name != NULL) { //nacteni retezce do %tmp_op1
                    printf("MOVE GF@%%tmp_op1 GF@%s\n", arg1.name);
                } else {
                    VariableValue *vv1 = arg1.data_type->VariableValue;
                    printf("MOVE GF@%%tmp_op1 string@");
                    print_string_escape(vv1->Known.String.value);
                    printf("\n");
                }
                
                if (arg2.name != NULL) { //nacteni indexu do %tmp_op2
                    printf("MOVE GF@%%tmp_op2 GF@%s\n", arg2.name);
                } else {
                    VariableValue *vv2 = arg2.data_type->VariableValue;
                    printf("MOVE GF@%%tmp_op2 int@%d\n", vv2->Known.Int.value);
                }
                
                printf("STRLEN GF@%%tmp_cmp GF@%%tmp_op1\n"); //zjisteni delky
                printf("LT GF@%%tmp_result GF@%%tmp_op2 int@0\n"); 
                printf("JUMPIFEQ ord_out_of_bounds_%d GF@%%tmp_result bool@true\n", current_ord); //kdyz index < 0, skok na chybu
                
                printf("LT GF@%%tmp_result GF@%%tmp_op2 GF@%%tmp_cmp\n"); 
                printf("JUMPIFEQ ord_out_of_bounds_%d GF@%%tmp_result bool@false\n", current_ord); //kdyz index >= delka, skok na chybu
                
                //povedeni prevodu (kdyz je bezpecny)
                printf("STRI2INT GF@%%tmp_result GF@%%tmp_op1 GF@%%tmp_op2\n");
                printf("JUMP ord_end_%d\n", current_ord);
                
                printf("LABEL ord_out_of_bounds_%d\n", current_ord);
                printf("MOVE GF@%%tmp_result int@-1\n"); //navrat -1 kdyz chyba
                
                printf("LABEL ord_end_%d\n", current_ord);
                printf("PUSHS GF@%%tmp_result\n");
            }
            break;

        case ArithmeticPart_Operation:
            generate_expression_stack(part->Operation.left_side);
            generate_expression_stack(part->Operation.right_side);
            switch (part->Operation.operation) {
                case Operation_Addition: {
                    static int add_cnt = 0;
                    int cur_add = add_cnt++;
                    
                    printf("POPS GF@%%tmp_op2\n");
                    printf("POPS GF@%%tmp_op1\n");
                    
                    //zjisteni typu leveho operandu
                    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op1\n");
                    
                    //pokud string -> konkatenace
                    printf("JUMPIFEQ add_str_%d GF@%%tmp_cmp string@string\n", cur_add);
                    
                    //zjisteni jestli je aspon jedno float
                    printf("JUMPIFEQ add_float_%d GF@%%tmp_cmp string@float\n", cur_add);
                    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op2\n");
                    printf("JUMPIFEQ add_float_%d GF@%%tmp_cmp string@float\n", cur_add);
                    
                    //obe int -> klasicke scitani
                    printf("ADD GF@%%tmp_result GF@%%tmp_op1 GF@%%tmp_op2\n");
                    printf("JUMP add_end_%d\n", cur_add);
                    
                    //kdyz string
                    printf("LABEL add_str_%d\n", cur_add);
                    printf("CONCAT GF@%%tmp_result GF@%%tmp_op1 GF@%%tmp_op2\n");
                    printf("JUMP add_end_%d\n", cur_add);
                    
                    //kdyz float (prip. konverze operandu)
                    printf("LABEL add_float_%d\n", cur_add);
                    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op1\n");
                    printf("JUMPIFNEQ add_c2_%d GF@%%tmp_cmp string@int\n", cur_add);
                    printf("INT2FLOAT GF@%%tmp_op1 GF@%%tmp_op1\n");
                    
                    printf("LABEL add_c2_%d\n", cur_add);
                    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op2\n");
                    printf("JUMPIFNEQ add_do_%d GF@%%tmp_cmp string@int\n", cur_add);
                    printf("INT2FLOAT GF@%%tmp_op2 GF@%%tmp_op2\n");
                    
                    printf("LABEL add_do_%d\n", cur_add);
                    printf("ADD GF@%%tmp_result GF@%%tmp_op1 GF@%%tmp_op2\n");
                    
                    printf("LABEL add_end_%d\n", cur_add);
                    printf("PUSHS GF@%%tmp_result\n");
                    break;
                }

                case Operation_Subtraction:     
                    printf("SUBS\n");
                    break;

                case Operation_Multiplication:     
                    printf("MULS\n");
                    break;

                case Operation_Division: {
                    static int div_counter = 0;
                    int current_div = div_counter++;
                    
                    //prvni ze zasobniku pravy operand
                    printf("POPS GF@%%tmp_op2\n");
                    printf("POPS GF@%%tmp_op1\n");
                    
                    //zjisteni typu prvniho a druheho operandu
                    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op1\n");
                    printf("JUMPIFEQ div_is_float_%d GF@%%tmp_cmp string@float\n", current_div);
                    
                    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op2\n");
                    printf("JUMPIFEQ div_is_float_%d GF@%%tmp_cmp string@float\n", current_div);
                    
                    //kdyz ani jeden float, delime IDIV
                    printf("IDIV GF@%%tmp_result GF@%%tmp_op1 GF@%%tmp_op2\n");
                    printf("JUMP div_end_%d\n", current_div);
                    
                    //kdyz je alespon jeden float, prevod vseho na float a DIV
                    printf("LABEL div_is_float_%d\n", current_div);
                    
                    //prip. konverze leveho a praveho operandu
                    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op1\n");
                    printf("JUMPIFNEQ div_conv2_%d GF@%%tmp_cmp string@int\n", current_div);
                    printf("INT2FLOAT GF@%%tmp_op1 GF@%%tmp_op1\n");
                    //pravy
                    printf("LABEL div_conv2_%d\n", current_div);
                    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op2\n");
                    printf("JUMPIFNEQ div_do_%d GF@%%tmp_cmp string@int\n", current_div);
                    printf("INT2FLOAT GF@%%tmp_op2 GF@%%tmp_op2\n");
                    
                    printf("LABEL div_do_%d\n", current_div); //kdyz oba float, deset. deleni
                    printf("DIV GF@%%tmp_result GF@%%tmp_op1 GF@%%tmp_op2\n");
                    
                    printf("LABEL div_end_%d\n", current_div);
                    printf("PUSHS GF@%%tmp_result\n");
                    break;
                }

                case Operation_Greater: 
                    printf("GTS\n");
                    break;

                case Operation_Less:    
                    printf("LTS\n");
                    break;

                case Operation_Equal:
                    printf("EQS\n");
                    break;

                case Operation_NotEqual:
                    printf("EQS\n");
                    printf("NOTS\n");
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
                    printf("POPS GF@%%tmp_discard\n");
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
    printf("DEFVAR GF@%%tmp_result\n"); //zalozeni pomoc. prom. pro vysledky text. operaci
    //pridano pro overovani nekolika casti
    printf("DEFVAR GF@%%tmp_op1\n"); 
    printf("DEFVAR GF@%%tmp_op2\n"); 
    printf("DEFVAR GF@%%tmp_cmp\n"); 
    printf("DEFVAR GF@%%tmp_discard\n"); //zalozeni promenne pro zahozeny vysledek
    return generate_ast_nodes(ast);
}
