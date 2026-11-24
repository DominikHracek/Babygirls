/**
 * @file generator.c
 * @author Lucie Kolářová <xkolarl00>
 * @brief Implementace generátoru cílového kódu IFJcode26.
 * Modul zpracovává abstraktní syntaktický strom (AST) a generuje 
 * odpovídající instrukce pro cílový zásobníkový a tříadresný jazyk IFJcode26,
 * včetně správy proměnných, volání funkcí, výrazů a řídicích struktur.
 */
#include "generator.h"
#include <stdio.h>
#include <string.h>

//ramec, ve kterem jsou ulozene uzivatelske promenne
#define VAR_FRAME "LF"

#define MAX_VARS 1024
static const char *declared_vars[MAX_VARS];
static int declared_count = 0;
//dopredna deklarace (funkce se volaji navzajem)
static int generate_expression_stack(ArithmeticPart *part);
static void print_string_escape(const char *str);
static int generate_ast_nodes(Ast *ast, int keep_last);
static void declare_vars_ast(Ast *ast);

/**
 * @brief Vyresetuje množinu jmen již deklarovaných proměnných.
 * Slouží k vymazání stavu před zpracováním nové uživatelské funkce,
 * aby proměnné z předchozí funkce neovlivňovaly nově analyzovaný scope.
 */
static void reset_declared_vars(void) {
    declared_count = 0;
}

/**
 * @brief Vygeneruje cílový kód pro podmíněný příkaz (if-else-elseif řetěz).
 * Vyhodnotí podmínku, zajistí skoky na základě pravdivosti a zpracuje
 * tělo větve then a případné větve else či else-if.
 * @param stmt Ukazatel na strukturu podmíněného příkazu v AST.
 * @return 0 při úspěšném vygenerování, 99 při vnitřní chybě.
 */
static int generate_if(IfStatement *stmt) {
    static int if_counter = 0;
    int id = if_counter++;
    if (generate_expression_stack(&stmt->condition->Arithmetic) != 0)
        return 99;
    printf("PUSHS bool@false\n");
    printf("JUMPIFEQS %%if_else_%d\n", id);
    if (generate_ast_nodes(&stmt->body, 0) != 0)
        return 99;
    printf("JUMP %%if_end_%d\n", id);
    printf("LABEL %%if_else_%d\n", id);
    Else *e = stmt->else_statement;
    if (e != NULL) {
        if (e->tag == Else_ElseIf) {
            if (generate_if(e->ElseIf) != 0)
                return 99;
        } else if (generate_ast_nodes(&e->Else_Statement.body, 0) != 0) {
            return 99;
        }
    }
    printf("LABEL %%if_end_%d\n", id);
    return 0;
}

/**
 * @brief Rekurzivně vyhledá a deklaruje proměnné v tělech podmíněného příkazu.
 * Projde větev then a případné větve else či zřetězené else-if a zajistí,
 * aby pro všechny nalezené lokální proměnné vznikla instrukce DEFVAR předem.
 * @param stmt Ukazatel na uzel podmíněného příkazu v AST.
 */
static void declare_vars_if(IfStatement *stmt) {
    declare_vars_ast(&stmt->body);
    Else *e = stmt->else_statement;
    if (e == NULL) return;
    if (e->tag == Else_ElseIf)
        declare_vars_if(e->ElseIf);
    else
        declare_vars_ast(&e->Else_Statement.body);
}

/**
 * @brief Vygeneruje kód pro implicitní konverzi hodnoty na vrcholu zásobníku na typ float.
 * Dynamicky ověří typ hodnoty na zásobníku; pokud je typu int, převede ji
 * na float instrukcí INT2FLOAT, jinak ji ponechá beze změny a vrátí zpět na zásobník.
 */
static void emit_coerce_to_double(void) {
    static int cnt = 0; 
    int id = cnt++;
    printf("POPS GF@%%tmp_op1\n");
    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op1\n");
    printf("JUMPIFNEQ %%coerce_%d GF@%%tmp_cmp string@int\n", id);
    printf("INT2FLOAT GF@%%tmp_op1 GF@%%tmp_op1\n");
    printf("LABEL %%coerce_%d\n", id);
    printf("PUSHS GF@%%tmp_op1\n");
}

//navratovy typ prave generovane funkce 
static DataType current_return_type = DataType_Unit;

/**
 * @brief Upraví návratovou hodnotu na vrcholu datového zásobníku podle návratového typu funkce.
 * U funkcí s návratovým typem Unit zahodí vypočtenou hodnotu a vloží nil@nil.
 * U funkcí s návratovým typem Double zajistí případnou implicitní konverzi z int na float.
 */
static void emit_fix_return_value(void) {
    if (current_return_type == DataType_Unit) {
        printf("POPS GF@%%tmp_discard\n");   //hodnota se zahodi
        printf("PUSHS nil@nil\n");
    } else if (current_return_type == DataType_Double) {
        emit_coerce_to_double();     
    }
}

/**
 * @brief Vypíše řetězec na standardní výstup ve formátu vyžadovaném jazykem IFJcode26.
 * Znaky s ASCII kódem 0–32 (bílé a řídicí znaky), 35 ('#') a 92 ('\')
 * převede na tříčíselnou escape sekvenci \xyz.
 * @param str Ukazatel na vstupní řetězec k výpisu.
 */
static void print_string_escape(const char *str) {
    if (str == NULL) return;
    
    for (int i = 0; str[i] != '\0'; i++) {
        unsigned char c = (unsigned char)str[i];
        if (c <= 32 || c == 35 || c == 92) { 
            printf("\\%03d", c);
        }
        else 
            putchar(c);
    }
}

/**
 * @brief Vyhodnotí všechny argumenty volání funkce a uloží je na datový zásobník.
 * Postupně zleva doprava zpracuje každý argument (ať už jde o proměnnou nebo složený výraz)
 * a vygeneruje instrukce pro uložení jejich hodnot na datový zásobník v pořadí zápisu.
 * @param args Ukazatel na strukturu se seznamem argumentů volání funkce z AST.
 * @return 0 při úspěšném vygenerování, 99 při vnitřní chybě.
 */
static int push_args(FunctionCallArguments *args) {
    for (int i = 0; i < args->length; i++) {
        if (args->items[i].name != NULL) {
            //jmeno promenne
            printf("PUSHS " VAR_FRAME "@%s\n", args->items[i].name);
        } else if (args->items[i].data_type != NULL) {
            //cely vyraz
            if (generate_expression_stack(args->items[i].data_type) != 0)
                return 99;
        }
    }
    return 0;
}

/**
 * @brief Rekurzivně vygeneruje cílový kód pro vyhodnocení výrazu na datovém zásobníku.
 * Zpracovává literály, identifikátory, volání vestavěných i uživatelských funkcí
 * a binární aritmetické, relační a logické operace včetně dynamických typových konverzí
 * (int na float) a přetížení operátoru '+' pro konkatenaci řetězců. Výsledek výrazu
 * vždy zanechá na vrcholu datového zásobníku.
 * @param part Ukazatel na uzel výrazu (ArithmeticPart) v AST.
 * @return 0 při úspěšném vygenerování, 99 při vnitřní chybě nebo neznámém typu výrazu.
 */
static int generate_expression_stack(ArithmeticPart *part) {
    if (part == NULL) return 0;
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
            printf("PUSHS " VAR_FRAME "@%s\n", part->Identifier.name);
            break;
        
        case ArithmeticPart_String:
            printf("PUSHS string@");
            print_string_escape(part->String.value);
            printf("\n");
            break;

        case ArithmeticPart_Boolean:
            printf("PUSHS bool@%s\n", part->Boolean.value ? "true" : "false");
            break;
        
        case ArithmeticPart_Not:
            if (generate_expression_stack(part->Not.operand) != 0)
                return 99;
            printf("NOTS\n");
            break;

        case ArithmeticPart_FunctionCall:
            if (strcmp(part->FunctionCall.name, "print") == 0) { //kontrola zda vestavena funkce print
                static int print_var_cnt = 0;
                for (int i = 0; i < part->FunctionCall.arguments.length; i++) {
                    if (part->FunctionCall.arguments.items[i].name != NULL) {
                        printf("PUSHS " VAR_FRAME "@%s\n", part->FunctionCall.arguments.items[i].name);
                    } else if (part->FunctionCall.arguments.items[i].data_type != NULL) {
                        generate_expression_stack(part->FunctionCall.arguments.items[i].data_type);
                    }
                    int cur_pv = print_var_cnt++;
                    printf("POPS GF@%%tmp_op1\n");
                    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op1\n");
                    printf("JUMPIFNEQ %%print_not_nil_%d GF@%%tmp_cmp string@nil\n", cur_pv);
                    printf("WRITE string@()\n"); // Unit
                    printf("JUMP %%print_end_%d\n", cur_pv);
                    printf("LABEL %%print_not_nil_%d\n", cur_pv);
                    printf("WRITE GF@%%tmp_op1\n");
                    printf("LABEL %%print_end_%d\n", cur_pv);
                }
                printf("PUSHS nil@nil\n"); //print vraci unit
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

            else if (strcmp(part->FunctionCall.name, "readBoolean") == 0) {
                static int r_cnt = 0; int cur_r = r_cnt++;
                printf("READ GF@%%tmp_read bool\n");
                printf("TYPE GF@%%tmp_cmp GF@%%tmp_read\n");
                printf("JUMPIFNEQ read_ok_b_%d GF@%%tmp_cmp string@nil\n", cur_r);
                printf("MOVE GF@%%tmp_read bool@false\n"); // pri chybe / EOF vrati false
                printf("LABEL read_ok_b_%d\n", cur_r);
                printf("PUSHS GF@%%tmp_read\n");
            }

            else if (strcmp(part->FunctionCall.name, "strLength") == 0) {
                if (push_args(&part->FunctionCall.arguments) != 0)
                    return 99;
                printf("POPS GF@%%tmp_op1\n");
                printf("STRLEN GF@%%tmp_result GF@%%tmp_op1\n");
                printf("PUSHS GF@%%tmp_result\n");
            }

            else if (strcmp(part->FunctionCall.name, "chr") == 0) {
                if (push_args(&part->FunctionCall.arguments) != 0)
                    return 99;
                printf("INT2CHARS\n");
            }
            else if (strcmp(part->FunctionCall.name, "ord") == 0) {
                static int ord_cnt = 0;
                int id = ord_cnt++;
                if (push_args(&part->FunctionCall.arguments) != 0)
                    return 99;
                printf("POPS GF@%%tmp_op2\n"); 
                printf("POPS GF@%%tmp_op1\n"); 
                printf("STRLEN GF@%%tmp_cmp GF@%%tmp_op1\n");
                printf("LT GF@%%tmp_result GF@%%tmp_op2 int@0\n");
                printf("JUMPIFEQ %%ord_fail_%d GF@%%tmp_result bool@true\n", id);
                printf("LT GF@%%tmp_result GF@%%tmp_op2 GF@%%tmp_cmp\n");
                printf("JUMPIFEQ %%ord_fail_%d GF@%%tmp_result bool@false\n", id);
                printf("STRI2INT GF@%%tmp_result GF@%%tmp_op1 GF@%%tmp_op2\n");
                printf("JUMP %%ord_end_%d\n", id);
                printf("LABEL %%ord_fail_%d\n", id);
                printf("MOVE GF@%%tmp_result int@-1\n");
                printf("LABEL %%ord_end_%d\n", id);
                printf("PUSHS GF@%%tmp_result\n");
            }
            else if (strcmp(part->FunctionCall.name, "toInt") == 0) {
                if (push_args(&part->FunctionCall.arguments) != 0)
                    return 99;
                printf("POPS GF@%%tmp_op1\n");
                printf("FLOAT2INT GF@%%tmp_result GF@%%tmp_op1\n");
                printf("PUSHS GF@%%tmp_result\n");
            }
            else if (strcmp(part->FunctionCall.name, "toStr") == 0) {
                static int tostr_cnt = 0;
                int id = tostr_cnt++;

                if (push_args(&part->FunctionCall.arguments) != 0)
                    return 99;
                printf("POPS GF@%%tmp_op1\n");
                printf("TYPE GF@%%tmp_cmp GF@%%tmp_op1\n");
                
                //zjisteni typu
                printf("JUMPIFEQ %%tostr_int_%d GF@%%tmp_cmp string@int\n", id);
                printf("JUMPIFEQ %%tostr_float_%d GF@%%tmp_cmp string@float\n", id);
                printf("JUMPIFEQ %%tostr_bool_%d GF@%%tmp_cmp string@bool\n", id);
                printf("JUMPIFEQ %%tostr_nil_%d GF@%%tmp_cmp string@nil\n", id);
                
                //vetev pro string, jen presunuti
                printf("MOVE GF@%%tmp_result GF@%%tmp_op1\n");
                printf("JUMP %%tostr_end_%d\n", id);
                
                printf("LABEL %%tostr_int_%d\n", id);
                printf("INT2STR GF@%%tmp_result GF@%%tmp_op1\n");
                printf("JUMP %%tostr_end_%d\n", id);
                
                printf("LABEL %%tostr_float_%d\n", id);
                printf("FLOAT2STR GF@%%tmp_result GF@%%tmp_op1\n");
                printf("JUMP %%tostr_end_%d\n", id);
                
                //vetev pro Boolean
                printf("LABEL %%tostr_bool_%d\n", id);
                printf("JUMPIFEQ %%tostr_bool_true_%d GF@%%tmp_op1 bool@true\n", id);
                printf("MOVE GF@%%tmp_result string@false\n");
                printf("JUMP %%tostr_end_%d\n", id);
                
                printf("LABEL %%tostr_bool_true_%d\n", id);
                printf("MOVE GF@%%tmp_result string@true\n");
                printf("JUMP %%tostr_end_%d\n", id);
                
                printf("LABEL %%tostr_nil_%d\n", id);
                printf("MOVE GF@%%tmp_result string@()\n");
                
                printf("LABEL %%tostr_end_%d\n", id);
                printf("PUSHS GF@%%tmp_result\n");
            }
            else if (strcmp(part->FunctionCall.name, "subStr") == 0) {
                static int substr_cnt = 0; int id = substr_cnt++;
                if (push_args(&part->FunctionCall.arguments) != 0)
                    return 99;
                printf("POPS GF@%%tmp_op3\n");                     //konec
                printf("POPS GF@%%tmp_op2\n");                     //start
                printf("POPS GF@%%tmp_op1\n");                     //hodnota
                printf("STRLEN GF@%%tmp_len GF@%%tmp_op1\n");

                printf("LT GF@%%tmp_cmp GF@%%tmp_op2 int@0\n");              //start < 0
                printf("JUMPIFEQ %%substr_err_%d GF@%%tmp_cmp bool@true\n", id);
                printf("LT GF@%%tmp_cmp GF@%%tmp_op3 int@0\n");              //konec < 0
                printf("JUMPIFEQ %%substr_err_%d GF@%%tmp_cmp bool@true\n", id);
                printf("GT GF@%%tmp_cmp GF@%%tmp_op2 GF@%%tmp_op3\n");       //start > end
                printf("JUMPIFEQ %%substr_err_%d GF@%%tmp_cmp bool@true\n", id);
                printf("LT GF@%%tmp_cmp GF@%%tmp_op2 GF@%%tmp_len\n");       //start >= len
                printf("JUMPIFEQ %%substr_err_%d GF@%%tmp_cmp bool@false\n", id);
                printf("GT GF@%%tmp_cmp GF@%%tmp_op3 GF@%%tmp_len\n");       //konec > len
                printf("JUMPIFEQ %%substr_err_%d GF@%%tmp_cmp bool@true\n", id);

                printf("MOVE GF@%%tmp_result string@\n");
                printf("LABEL %%substr_loop_%d\n", id);
                printf("JUMPIFEQ %%substr_end_%d GF@%%tmp_op2 GF@%%tmp_op3\n", id);
                printf("GETCHAR GF@%%tmp_char GF@%%tmp_op1 GF@%%tmp_op2\n");
                printf("CONCAT GF@%%tmp_result GF@%%tmp_result GF@%%tmp_char\n");
                printf("ADD GF@%%tmp_op2 GF@%%tmp_op2 int@1\n");
                printf("JUMP %%substr_loop_%d\n", id);
                printf("LABEL %%substr_end_%d\n", id);
                printf("PUSHS GF@%%tmp_result\n");
                printf("JUMP %%substr_done_%d\n", id);
                printf("LABEL %%substr_err_%d\n", id);
                printf("EXIT int@40\n");
                printf("LABEL %%substr_done_%d\n", id);
            }
            else { //volani uzivatel. funkci
                if (push_args(&part->FunctionCall.arguments) != 0)
                    return 99;
                printf("CREATEFRAME\n");
                for (int i = part->FunctionCall.arguments.length - 1; i >= 0; i--) {
                    printf("DEFVAR TF@%%arg_%d\n", i);
                    printf("POPS TF@%%arg_%d\n", i);
                }
                printf("PUSHFRAME\n");
                printf("CALL $%%func_%s\n", part->FunctionCall.name);
            }
            break;

        case ArithmeticPart_Operation:
        //vyhodnoceni pro && (prava str. se nevyhodnti, pokud je leva false)
            if (part->Operation.operation == Operation_And) {
                static int and_cnt = 0;
                int id = and_cnt++;
                if (generate_expression_stack(part->Operation.left_side) != 0)
                    return 99;
                printf("POPS GF@%%tmp_op1\n");
                printf("JUMPIFEQ %%and_false_%d GF@%%tmp_op1 bool@false\n", id);
                if (generate_expression_stack(part->Operation.right_side) != 0)
                    return 99;
                printf("JUMP %%and_end_%d\n", id);
                printf("LABEL %%and_false_%d\n", id);
                printf("PUSHS bool@false\n");
                printf("LABEL %%and_end_%d\n", id);
                break;
            }

            //vyhodnoceni pro || (prava strana se nevyhodnoti, pokud je leva true)
            if (part->Operation.operation == Operation_Or) {
                static int or_cnt = 0;
                int id = or_cnt++;
                if (generate_expression_stack(part->Operation.left_side) != 0)
                    return 99;
                printf("POPS GF@%%tmp_op1\n");
                printf("JUMPIFEQ %%or_true_%d GF@%%tmp_op1 bool@true\n", id);
                if (generate_expression_stack(part->Operation.right_side) != 0)
                    return 99;
                printf("JUMP %%or_end_%d\n", id);
                printf("LABEL %%or_true_%d\n", id);
                printf("PUSHS bool@true\n");
                printf("LABEL %%or_end_%d\n", id);
                break;
            }
            if (generate_expression_stack(part->Operation.left_side) != 0)
                return 99;
            if (generate_expression_stack(part->Operation.right_side) != 0)
                return 99;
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
                
                case Operation_Subtraction:
                case Operation_Multiplication:
                case Operation_Greater:
                case Operation_Less:
                case Operation_Equal:
                case Operation_NotEqual:
                case Operation_LessEqual:
                case Operation_GreaterEqual: {
                    static int op_cnt = 0;
                    int cur_op = op_cnt++;
                    const char *inst = "";
                    const char *not_inst = NULL;

                    switch (part->Operation.operation) {
                        case Operation_Subtraction: inst = "SUB"; break;
                        case Operation_Multiplication: inst = "MUL"; break;
                        case Operation_Greater: inst = "GT"; break;
                        case Operation_Less: inst = "LT"; break;
                        case Operation_Equal: inst = "EQ"; break;
                        case Operation_NotEqual: inst = "EQ"; not_inst = "NOT"; break; //a != b je NOT(a == b)
                        case Operation_LessEqual: inst = "GT"; not_inst = "NOT"; break; //a <= b je NOT(a > b)
                        case Operation_GreaterEqual: inst = "LT"; not_inst = "NOT"; break; //a >= b je NOT(a < b)
                        default: break;
                    }
                    printf("POPS GF@%%tmp_op2\n");
                    printf("POPS GF@%%tmp_op1\n");

                    //zjisteni zda alespon jeden operand float
                    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op1\n");
                    printf("JUMPIFEQ op_float_%d GF@%%tmp_cmp string@float\n", cur_op);
                    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op2\n");
                    printf("JUMPIFEQ op_float_%d GF@%%tmp_cmp string@float\n", cur_op);
                    
                    printf("JUMP op_do_%d\n", cur_op); ///zadne floaty -> skok rovnou na operaci
                    
                    //vetev pro konverzi int na float
                    printf("LABEL op_float_%d\n", cur_op);
                    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op1\n");
                    printf("JUMPIFNEQ op_c2_%d GF@%%tmp_cmp string@int\n", cur_op);
                    printf("INT2FLOAT GF@%%tmp_op1 GF@%%tmp_op1\n");
                    
                    printf("LABEL op_c2_%d\n", cur_op);
                    printf("TYPE GF@%%tmp_cmp GF@%%tmp_op2\n");
                    printf("JUMPIFNEQ op_do_%d GF@%%tmp_cmp string@int\n", cur_op);
                    printf("INT2FLOAT GF@%%tmp_op2 GF@%%tmp_op2\n");
                    
                    printf("LABEL op_do_%d\n", cur_op);
                    printf("%s GF@%%tmp_result GF@%%tmp_op1 GF@%%tmp_op2\n", inst); //provedeni instrukce
                    
                    if (not_inst != NULL) { //negace pro odvozene operatory (<=, >=, !=)
                        printf("%s GF@%%tmp_result GF@%%tmp_result\n", not_inst);
                    }
                    printf("PUSHS GF@%%tmp_result\n"); //vlozeni vysledku na zas.
                    break;
                }

                default:
                    break;
        }
        break;

    default:
            fprintf(stderr, "Neznámý typ výrazu!\n");
            return 99;
    }
    return 0;
}

/**
 * @brief Zajistí jedinečnou deklaraci lokální proměnné v aktuálním rámci.
 * Zkontroluje, zda proměnná daného jména ještě nebyla v aktuální funkci deklarována;
 * pokud ne, vygeneruje instrukci DEFVAR a jméno si uloží do evidence declared_vars.
 * @param name Název deklarované proměnné.
 */
static void declare_var(const char *name) {
    for (int i = 0; i < declared_count; i++) {
        if (strcmp(declared_vars[i], name) == 0) return;
    }
    printf("DEFVAR " VAR_FRAME "@%s\n", name);
    if (declared_count < MAX_VARS) {
        declared_vars[declared_count++] = name;
    }
}

/**
 * @brief Rekurzivně projde AST a předem vygeneruje deklarace všech lokálních proměnných.
 * Vyhledává definice proměnných napříč příkazy i vnořenými bloky (cykly while a podmínky if)
 * a pro každou unikátní proměnnou zajistí vypsání instrukce DEFVAR na začátku funkce.
 * @param ast Ukazatel na strukturu AST (tělo funkce nebo bloku).
 */
static void declare_vars_ast(Ast *ast) {
    for (int i = 0; i < ast->length; i++) {
        AstPart *p = &ast->parts[i];
        switch (p->tag) {
            case Statement:
                if (p->Statement.left_side != NULL &&
                    p->Statement.left_side->tag == StatementLeftSide_VariableDefinition) {
                    declare_var(p->Statement.left_side->VariableDefinition.name);
                }
                break;
            case While: 
                declare_vars_ast(&p->While.body); 
                break;
            case If:
                declare_vars_if(&p->If);
                break;
            default: 
                break;
        }
    }
}

/**
 * @brief Rekurzivně prochází uzly abstraktního syntaktického stromu (AST) a generuje cílový kód.
 * Zpracovává příkazy (definice proměnných, přiřazení, samostatné výrazy), řídicí struktury
 * (cykly while, podmínky if), definice uživatelských funkcí a příkazy return.
 * @param ast Ukazatel na blok uzlů AST ke zpracování.
 * @param keep_last Příznak určující, zda má výsledek posledního příkazu v bloku zůstat
 *                  na datovém zásobníku (1 pro tělo funkce kvůli implicitnímu návratu, 0 pro běžné bloky).
 * @return 0 při úspěšném vygenerování, 99 při vnitřní chybě nebo neznámém uzlu AST.
 */
static int generate_ast_nodes(Ast *ast, int keep_last) {
    //kdyz blok uplne prazdny, navrat Unit
    if (ast->length == 0) {
        if (keep_last) printf("PUSHS nil@nil\n");
        return 0;
    }
    for (int i = 0; i < ast->length; i++) {
        AstPart part = ast->parts[i];
        int is_last = (i == ast->length - 1); //zda je to posledni prikaz v bloku
        int push_nil = 0; //pomocna promenna, kdyz je posledni prikaz definice/cyklus
        switch(part.tag){
            case Import:
                if (is_last && keep_last)
                    push_nil = 1;
                break;

            case Statement:
                if (part.Statement.left_side != NULL) {
                    //je to def. nove promenne (val/var)
                    if (part.Statement.left_side->tag == StatementLeftSide_VariableDefinition) {
                        if (generate_expression_stack(&part.Statement.right_side) != 0)
                            return 99; //pripadna chyba
                        //kontrola konverze,kdyz promenna typu double, nutny prevod
                        if (part.Statement.left_side->VariableDefinition.data_type != NULL &&
                            *part.Statement.left_side->VariableDefinition.data_type == DataType_Double) {
                            emit_coerce_to_double();
                        }
                        printf("POPS " VAR_FRAME "@%s\n", part.Statement.left_side->VariableDefinition.name);
                    } 
                    //je to jenom prirazeni do existujici promenne
                    else if (part.Statement.left_side->tag == StatementLeftSide_Identifier) {
                        if (generate_expression_stack(&part.Statement.right_side) != 0)
                            return 99;
                        printf("POPS " VAR_FRAME "@%s\n", part.Statement.left_side->Identifier.name);
                    }
                    if (is_last && keep_last)
                        push_nil = 1; //prirazeni nevraci hodnotu, vlozeni nil
                } else {
                    //jen samostatny vyraz, vysledek se ulozi do pomocne promenne a zahodi
                    if (generate_expression_stack(&part.Statement.right_side) != 0)
                        return 99;
                    if (!is_last || !keep_last) {
                        printf("POPS GF@%%tmp_discard\n");
                    }
                }   
                break;
            
            case While: {
                static int while_counter = 0;
                int current_while = while_counter++;
                printf("LABEL %%while_start_%d\n", current_while);
                if (generate_expression_stack(&part.While.condition->Arithmetic) != 0)
                    return 99;
                printf("PUSHS bool@false\n");
                printf("JUMPIFEQS %%while_end_%d\n", current_while);
                if (generate_ast_nodes(&part.While.body, 0) != 0)
                    return 99; //vnitrek while se nevraci
                printf("JUMP %%while_start_%d\n", current_while);
                printf("LABEL %%while_end_%d\n", current_while);
                if (is_last && keep_last)
                    push_nil = 1; //while nevraci hodnotu, vlozi nil
                break;
            }

            case Function: {
                printf("LABEL $%%func_%s\n", part.Function.signature.name);
                reset_declared_vars(); //vyprazdneni mnoziny dekl. promennych pro novou funkci

                //preklopeni parametru z tf na lf
                for (int p = 0; p < part.Function.signature.args.length; p++) {
                    const char *param_name = part.Function.signature.args.items[p].name;
                    if (declared_count < MAX_VARS) { //registrace do seznamu, at ho declare_vars_ast neudela znovu
                        declared_vars[declared_count++] = param_name;
                    }
                    printf("DEFVAR " VAR_FRAME "@%s\n", param_name);
                    printf("MOVE " VAR_FRAME "@%s " VAR_FRAME "@%%arg_%d\n", param_name, p);
                    if (part.Function.signature.args.items[p].data_type != NULL && *part.Function.signature.args.items[p].data_type == DataType_Double) {
                        printf("PUSHS " VAR_FRAME "@%s\n", param_name);
                        emit_coerce_to_double();
                        printf("POPS " VAR_FRAME "@%s\n", param_name);
                    }
                }
                declare_vars_ast(&part.Function.body); //zalozeni vsech lokalnich promennych predem
                current_return_type = part.Function.signature.return_type;
                //vygenerovani samotneho tela funkce (s parametrem 1 = nech posledni hodnotu na zasobniku)
                if (generate_ast_nodes(&part.Function.body, 1) != 0)
                    return 99;
                emit_fix_return_value();
                
                //uklizeni ramce, navrat odkud zavolal call
                printf("POPFRAME\n");
                printf("RETURN\n");
                break;
            }

            case If:
                if (generate_if(&part.If) != 0)
                    return 99;
                if (is_last && keep_last)
                    push_nil = 1; //podmineny prikaz nevraci hodnotu
            break;
            
            case Return:
                if (generate_expression_stack(&ast->parts[i].Return.expression) != 0)
                    return 99;
                emit_fix_return_value(); 
                printf("POPFRAME\n");
                printf("RETURN\n");
                break;
           default:
                fprintf(stderr, "Generátor: Neznámý uzel AST!\n");
                return 99;
        }
        if (push_nil) {
            printf("PUSHS nil@nil\n"); //kdyz by byl posledni prikaz blok nebo prirazeni
        }
    }
    return 0;
}

/**
 * @brief Hlavní vstupní funkce generátoru cílového kódu IFJcode26.
 * Vypíše povinnou hlavičku programu, deklaruje globální pomocné proměnné v rámci GF,
 * vygeneruje počáteční volání vstupní funkce main s následným ukončením programu
 * a poté spustí generování kódu pro všechny uzly abstraktního syntaktického stromu.
 * @param ast Ukazatel na kořenovou strukturu abstraktního syntaktického stromu (AST).
 * @return 0 při úspěšném vygenerování celého programu, 99 při vnitřní chybě.
 */
int generate_code(Ast *ast) {
    printf(".IFJcode26\n");     //povinna hlavicka
    printf("DEFVAR GF@%%tmp_read\n"); //zalozeni pomocne promenne pro cteni z klavesnice
    printf("DEFVAR GF@%%tmp_result\n"); //zalozeni pomoc. prom. pro vysledky text. operaci
    //pridano pro overovani nekolika casti
    printf("DEFVAR GF@%%tmp_op1\n"); 
    printf("DEFVAR GF@%%tmp_op2\n"); 
    printf("DEFVAR GF@%%tmp_cmp\n");  
    printf("DEFVAR GF@%%tmp_discard\n"); //zalozeni promenne pro zahozeny vysledek
    //pridano pro substr
    printf("DEFVAR GF@%%tmp_op3\n");
    printf("DEFVAR GF@%%tmp_len\n");
    printf("DEFVAR GF@%%tmp_char\n");

    reset_declared_vars();

    for (int i = 0; i < ast->length; i++) { //nejprve zavolani vstupni fce main
        if (ast->parts[i].tag == Function && ast->parts[i].Function.signature.is_main) {
            printf("CREATEFRAME\n");
            printf("PUSHFRAME\n");
            printf("CALL $%%func_%s\n", ast->parts[i].Function.signature.name);
            printf("EXIT int@0\n"); //kdyz main skonci, program se ihned ukonci
            break;
        }
    }
    return generate_ast_nodes(ast, 0);
}
