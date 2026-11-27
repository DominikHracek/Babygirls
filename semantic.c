/**
 * @file semantic.c
 * @author Maľar Samuel <xmalars00>
 * @brief Implementace sémantického analyzátoru jazyka IFJ26.
 *
 * @details Analyzátor je volán z parseru (parser.c) po dokončení syntaktické
 * analýzy a prochází vytvořený abstraktní syntaktický strom (AST). Kontroluje
 * definice a použití proměnných a funkcí, typovou kompatibilitu výrazů a
 * přiřazení, volání funkcí (počet a typy argumentů) a návratové hodnoty funkcí.
 * Chyby hlásí návratovým kódem, který parser předá dál.
 */

/**
 * @defgroup semantic Sémantická analýza
 * @brief Kontroly definic, typů, rozsahů platnosti a návratových hodnot nad
 * AST.
 * @{
 */

#include "semantic.h"
#include "symtable.h"
// Požadováno kvůli funkci strdup()
#define _POSIX_C_SOURCE 200809L
#include "errors.h"
#include "parser.h"
#include <stdlib.h>
#include <string.h>

/**
 * @brief Stav analýzy funkce, jejíž tělo se právě zpracovává.
 *
 * Informace se používají při kontrole příkazu `return`, který musí ležet uvnitř
 * funkce a jehož hodnota musí odpovídat deklarovanému návratovému typu.
 */
static struct {
    /** Nachází se analýza právě uvnitř těla funkce?*/
    int body_indicator;
    /** Deklarovaný návratový typ funkce, jejíž tělo se analyzuje */
    DataType current_function_datatype;
} current_function;

/**
 * @brief Počet dosud nalezených funkcí s anotací \@main.
 *
 * Podle zadání musí být v programu právě jedna taková funkce.
 */
int main_count = 0;

/**
 * @brief Ověří, zda je hodnota daného typu kompatibilní s očekávaným typem.
 *
 * Kompatibilní jsou tyto případy:
 * - jeden z typů je DataType_Any (vestavěné funkce print, toStr apod.),
 * - oba typy jsou shodné,
 * - cílový typ je Double a hodnota je Int (jediná implicitní konverze jazyka
 * IFJ26).
 */
int compare_datatypes(DataType left_side_target, DataType right_side_value) {
    // typ Any se používá u vestavěných funkcí print, toStr apod., hodí se
    // jakýkoli typ
    if ((left_side_target == DataType_Any) ||
        (right_side_value == DataType_Any)) {
        return 0;
    }
    // oba typy jsou shodné
    if (left_side_target == right_side_value) {
        return 0;
    }
    // implicitní konverze Int na Double (opačným směrem neexistuje)
    if ((left_side_target == DataType_Double) &&
        (right_side_value == DataType_Int)) {
        return 0;
    }
    return INCOMPATIBLE_TYPES;
}

/**
 * @brief Ověří, zda lze dva operandy použít společně v jedné operaci.
 *
 * Na rozdíl od compare_datatypes() je kombinace Int a Double je povolena
 * v obou pořadích. Funkce kontroluje pouze kompatibilitu dvojice, výsledný typ
 * operace neurčuje.
 */
int operation_datatype_check(DataType left_side_target,
                             DataType right_side_value) {
    // typ Any se používá u vestavěných funkcí print, toStr apod., hodí se
    // jakýkoli typ
    if ((left_side_target == DataType_Any) ||
        (right_side_value == DataType_Any)) {
        return 0;
    }
    // oba typy jsou shodné
    if (left_side_target == right_side_value) {
        return 0;
    }
    // konverze mezi Int a Double (v obou směrech)
    if (((left_side_target == DataType_Double) &&
         (right_side_value == DataType_Int)) ||
        ((left_side_target == DataType_Int) &&
         (right_side_value == DataType_Double))) {
        return 0;
    }
    return INCOMPATIBLE_TYPES;
}

/**
 * @brief Zjistí, zda blok končí příkazem `return` na všech cestách.
 *
 * Blok končí návratem, pokud jeho poslední příkaz je `return`, nebo je to
 * příkaz `if`, jehož všechny větve (rekurzivně) končí návratem. Prázdný blok
 * návratem nekončí.
 */
int function_ends_with_return(Ast *body) {
    if (body->length == 0)
        return 0;
    AstPart *last = &body->parts[body->length - 1];
    if (last->tag == Return)
        return 1;
    if (last->tag == If)
        return if_all_branches_return(&last->If);
    return 0;
}

/**
 * @brief Zjistí, zda všechny větve příkazu `if` končí příkazem `return`.
 *
 * Kontroluje větev `then`, případně řetězec `else if` a závěrečnou větev
 * `else`. Příkaz bez větve `else` nemůže mít návrat na všech cestách, proto
 * vrací 0.
 */
int if_all_branches_return(IfStatement *s) {
    if (!function_ends_with_return(&s->body) || s->else_statement == NULL)
        return 0;
    Else *e = s->else_statement;
    if (e->tag == Else_ElseIf)
        return if_all_branches_return(e->ElseIf);
    return function_ends_with_return(&e->Else_Statement.body);
}

/**
 * @brief Zkontroluje definici funkce včetně jejího těla a návratového typu.
 *
 * Postup:
 * -# U funkce s anotací \@main ověří, že je jediná (jinak redefinice), nemá
 * parametry a vrací Unit.
 * -# Otevře nový rozsah platnosti a vloží do něj parametry jako
 * nemodifikovatelné proměnné.
 * -# Analyzuje tělo funkce (analyze_ast()).
 * -# Zkontroluje typ výsledku těla podle posledního příkazu: výraz určuje
 * návratový typ, definice proměnné, přiřazení a cyklus mají typ Unit, `if` na
 * konci musí mít `return` ve všech větvích (pokud funkce nevrací Unit) a
 * samotný `return` byl zkontrolován už v analyze_ast(). U funkce s deklarovaným
 * typem Unit se výsledek zahazuje.
 */
int function_handling(Parser *self, AstPart function) {
    // zkontroluje signaturu, zda jde o funkci \@main
    if (function.Function.signature.is_main == 1) {
        if (main_count >= 1) {
            return REDEFINED_SEMANTICS;
        }
        main_count++;
        if (function.Function.signature.args.length != 0) {
            return INVALID_FUNCTION_ARGUMENTS;
        }
        if (function.Function.signature.return_type != DataType_Unit) {
            return INCOMPATIBLE_TYPES;
        }
    }

    if (symtable_enter_scope(self->symtable) != 0) {
        return INTERNAL_ERROR;
    }
    // pro každý parametr funkce vytvoří symbol a vloží ho do tabulky symbolů
    for (int i = 0; i < function.Function.signature.args.length; i++) {
        FunctionSignatureArgument *source =
            &function.Function.signature.args.items[i];
        // symbol je alokován na haldě a po vložení ho vlastní hashovací tabulka
        Symbol *element = malloc(sizeof(Symbol));
        if (element == NULL) {
            return INTERNAL_ERROR;
        }
        element->tag = Symbol_Variable;
        element->Variable.mut = 0;
        element->Variable.name = strdup(source->name);
        if (element->Variable.name == NULL ||
            create_unknown_variable_data_type(source->data_type,
                                              &element->Variable.data_type)) {
            free(element->Variable.name);
            free(element);
            symtable_leave_scope(self->symtable);
            return INTERNAL_ERROR;
        }
        if (symtable_insert(self->symtable, element) != 0) {
            symtable_leave_scope(self->symtable);
            return REDEFINED_SEMANTICS;
        }
    }
    // uloží návratový typ aktuální funkce a nastaví body_indicator na 1,
    // protože se vstupuje do těla
    current_function.body_indicator = 1;
    current_function.current_function_datatype =
        function.Function.signature.return_type;
    // projde tělo funkce a analyzuje každý příkaz podle jeho tagu
    int result = analyze_ast(self, &function.Function.body);
    // po opuštění těla funkce sníží body_indicator
    current_function.body_indicator--;

    if (result != 0) {
        return result; // analýza těla vrátila konkrétní chybový kód
    }
    // délka těla funkce a typ jeho posledního příkazu (výchozí je Unit)
    int body_lenght = function.Function.body.length;
    DataType return_type_last_item = DataType_Unit;
    DataType declared_return_type = function.Function.signature.return_type;
    // funkce s deklarovaným typem Unit výsledek těla zahazuje, další kontrola
    // není potřeba
    int already_checked = (declared_return_type == DataType_Unit);

    if (body_lenght > 0) {
        int value = 0;
        AstPart *ls = &function.Function.body.parts[body_lenght - 1];
        switch (ls->tag) {
            // samostatný výraz na řádku, např. 'a' nebo '1' či '3.14'
        case Arithmetic:
            value =
                expression_type(self, &ls->Arithmetic, &return_type_last_item);
            if (value != 0) {
                return value;
            }
            break;
        case Return:
            // není co kontrolovat, typ návratové hodnoty ověřil případ Return v
            // analyze_ast()
            already_checked = 1;
            break;
        case Statement:
            if (ls->Statement.left_side == NULL) {
                // příkaz bez levé strany (např. volání funkce): typ určuje
                // pravá strana
                int value = expression_type(self, &ls->Statement.right_side,
                                            &return_type_last_item);
                if (value != 0) {
                    return value;
                }
            }
            // definice proměnné a přiřazení mají výsledek Unit
            break;
        case If:
            // if na konci těla funkce, která nevrací Unit, musí mít return ve
            // všech větvích
            if ((declared_return_type != DataType_Unit) &&
                (!if_all_branches_return(&ls->If))) {

                return INCOMPATIBLE_TYPES;
            }
            already_checked = 1;
            break;
        case While: // cyklus má výsledek Unit
            break;
        }
    }
    // typ výsledku těla musí odpovídat deklarovanému návratovému typu
    if ((compare_datatypes(declared_return_type, return_type_last_item) != 0) &&
        (already_checked != 1)) {
        return INCOMPATIBLE_TYPES;
    }
    symtable_leave_scope(self->symtable);

    return 0;
}

/**
 * @brief Zkontroluje definici proměnné (`val` nebo `var`) a vloží ji do tabulky
 * symbolů.
 *
 * Je-li v definici uveden typ, musí být s ním výraz na pravé straně
 * kompatibilní a proměnná dostane uvedený typ (např. `var d: Double = 1` je
 * Double, ne Int). Není-li typ uveden, odvodí se z pravé strany. Redefinice se
 * hledá pouze v nejvnitřnějším rozsahu platnosti, takže definice může překrýt
 * (shadowing) proměnnou z nadřazeného bloku.
 */
int variable_definition_handling(Parser *self, StatementLeftSide *definition,
                                 DataType right_side_datatype) {
    // typ, který proměnná dostane při uložení do tabulky symbolů
    DataType variable_datatype = right_side_datatype;
    // typ v definici je nepovinný, je-li uveden, musí s ním být pravá
    // strana kompatibilní, jinak se typ odvodí z pravé strany
    if (definition->VariableDefinition.data_type != NULL) {
        DataType left_side_datatype = *definition->VariableDefinition.data_type;
        if (compare_datatypes(left_side_datatype, right_side_datatype) != 0) {
            return INCOMPATIBLE_TYPES;
        }
        // 'var beno: Double = 1': kdyby se proměnná uložila s typem pravé
        // strany, z Double by se stal Int. Proto se uloží uvedený typ (Double)
        variable_datatype = left_side_datatype;
    }
    // kontrola redefinice: hledá se jen v nejvnitřnějším rozsahu platnosti,
    // takže proměnná z nadřazeného bloku může být překryta (shadowing)
    Symbol *lookup_element =
        symtable_get_local(self->symtable, definition->VariableDefinition.name);
    // proměnná téhož jména už v tomto bloku existuje, jde o redefinici
    if ((lookup_element != NULL) && (lookup_element->tag == Symbol_Variable)) {
        return REDEFINED_SEMANTICS;
    }
    // jinak se proměnná vloží do tabulky symbolů i s jejími údaji
    Symbol *entry = malloc(sizeof(Symbol));
    if (entry == NULL) {
        return INTERNAL_ERROR;
    }
    entry->tag = Symbol_Variable;
    entry->Variable.mut = definition->VariableDefinition.mutability;
    entry->Variable.name =
        strdup(definition->VariableDefinition
                   .name); // název je kopie, nikdy ne ukazatel do AST
    // proměnná dostane typ určený výše (uvedený v definici, nebo odvozený z
    // pravé strany)
    if (entry->Variable.name == NULL ||
        create_unknown_variable_data_type(&variable_datatype,
                                          &entry->Variable.data_type) != 0) {
        free(entry->Variable.name);
        free(entry);
        return INTERNAL_ERROR;
    }
    symtable_insert(self->symtable, entry);
    return 0;
}

/**
 * @brief Zjistí datový typ proměnné uložené v tabulce symbolů.
 */
DataType variable_type(Symbol *entry) {
    // datový typ proměnné uložený v symbolu
    VariableDataType *value = entry->Variable.data_type;
    if (value->tag == Unknown) {
        return value->Unknown;
    }
    switch (value->Known.tag) {
    case DataTypeWithValue_Int:
        return DataType_Int;
    case DataTypeWithValue_String:
        return DataType_String;
    case DataTypeWithValue_Double:
        return DataType_Double;
    case DataTypeWithValue_Unit:
        return DataType_Unit;
    case DataTypeWithValue_Boolean:
        return DataType_Boolean;
    }
    return DataType_Any;
}

/**
 * @brief Zkontroluje přiřazení hodnoty do existující proměnné.
 *
 * Proměnná musí být dříve definovaná, modifikovatelná (`var`) a typ přiřazované
 * hodnoty musí být s typem proměnné kompatibilní.
 */
int variable_identifier_handling(Parser *self, StatementLeftSide *identication,
                                 DataType right_side_datatype) {
    // vyhledá proměnnou v tabulce symbolů (od nejvnitřnějšího rozsahu směrem
    // ven)
    Symbol *entry = symtable_get(self->symtable, identication->Identifier.name);
    // symbol neexistuje, nebo to není proměnná
    if (entry == NULL || entry->tag != Symbol_Variable) {
        return UNDEFINED_SEMANTICS;
    }
    // kontrola modifikovatelnosti: val má mut = 0 a parametry funkce se v
    // function_handling() také vkládají s mut = 0
    if (entry->Variable.mut != 1) {
        return WRITE_TO_IMMUTABLE;
    }
    // typ proměnné se porovná s typem hodnoty, povolena je implicitní konverze
    // Int na Double
    DataType left_side_datatype = variable_type(entry);
    if ((left_side_datatype != right_side_datatype) &&
        (compare_datatypes(left_side_datatype, right_side_datatype) != 0)) {

        return INCOMPATIBLE_TYPES;
    }
    return 0;
}

/**
 * @brief Určí datový typ výrazu a zkontroluje jeho sémantickou správnost.
 *
 * Funkce prochází výraz rekurzivně. Typ výrazu vrací nepřímo přes ukazatel
 * @p expression_datatype. Podle tagu výrazu platí:
 * - literály (Int, Double, String, Boolean, Unit) mají odpovídající typ,
 * - identifikátor musí být definovaná proměnná a výsledkem je její typ,
 * - volání funkce musí odkazovat na existující funkci a počet i typy argumentů
 * musí odpovídat signatuře; výsledkem je návratový typ funkce,
 * - operace: nejprve se určí typy obou operandů (nejdřív pravého, potom
 * levého), potom se zkontroluje jejich kompatibilita podle operátoru:
 *   - `+`: číselné operandy, nebo dva řetězce; řetězec nelze sčítat s Int ani
 * Unit,
 *   - `-`, `*`, `/`: číselné operandy (Int a Double),
 *   - relační operátory: kompatibilní operandy, výsledek je Boolean,
 *   - `&&`, `||`: levý operand musí být Boolean, výsledek je Boolean.
 */
int expression_type(Parser *self, ArithmeticPart *arithmetic,
                    DataType *expression_datatype) {
    int result = 0;
    DataType left, right;
    Symbol *identifier = NULL;
    Symbol *fun_call = NULL;
    switch (arithmetic->tag) {
    case ArithmeticPart_Int:
        *expression_datatype = DataType_Int;
        break;
    case ArithmeticPart_Boolean:
        *expression_datatype = DataType_Boolean;
        break;
    case ArithmeticPart_Double:
        *expression_datatype = DataType_Double;
        break;
    case ArithmeticPart_String:
        *expression_datatype = DataType_String;
        break;
    case ArithmeticPart_Unit:
        *expression_datatype = DataType_Unit;
        break;
    case ArithmeticPart_Operation:
        // nejprve se rekurzivně určí typ pravého a potom levého operandu, poté
        // se zkontroluje jejich kompatibilita a určí typ celého výrazu
        result =
            expression_type(self, arithmetic->Operation.right_side, &right);
        if (result != 0) {
            return result;
        }
        // rekurzivní volání pro levý operand
        result = expression_type(self, arithmetic->Operation.left_side, &left);
        if (result != 0) {
            return result;
        }

        switch (arithmetic->Operation.operation) {
        case Operation_Addition:
            // operandy musí být kompatibilní (číselné), nebo musí jít o řetězce
            if ((operation_datatype_check(left, right) != 0) &&
                (left != DataType_String)) {

                return INCOMPATIBLE_TYPES;
            }

            if (left != DataType_Boolean) {
                return INCOMPATIBLE_TYPES;
            }

            // řetězec nelze sčítat s typem Unit
            if (((left == DataType_String) && (right == DataType_Unit)) ||
                ((left == DataType_Unit) && (right == DataType_String))) {
                return INCOMPATIBLE_TYPES;
            }
            // řetězec nelze sčítat s Int, nejprve je nutné použít toStr()
            if (((left == DataType_String) && (right == DataType_Int)) ||
                ((left == DataType_Int) && (right == DataType_String))) {
                return INCOMPATIBLE_TYPES;
            }
            *expression_datatype = left;

            break;
        case Operation_Subtraction:
        case Operation_Multiplication:
        case Operation_Division:
            if (operation_datatype_check(left, right) != 0) {
                return INCOMPATIBLE_TYPES;
            }
            // řetězce nelze odčítat, násobit ani dělit
            if ((left == DataType_String) && (right == DataType_String) &&
                left != DataType_Boolean) {
                return INCOMPATIBLE_TYPES;
            }
            *expression_datatype = left;
            break;
        case Operation_Less:
        case Operation_LessEqual:
        case Operation_Greater:
        case Operation_GreaterEqual:
        case Operation_Equal:
        case Operation_NotEqual:
            // operandy musí být kompatibilní (stejný typ, nebo kombinace Int a
            // Double)
            if (operation_datatype_check(left, right))
                return INCOMPATIBLE_TYPES;
            // výsledkem relační operace je pravdivostní hodnota, tedy Boolean
            *expression_datatype = DataType_Boolean;
            break;
        case Operation_And:
        case Operation_Or:
            // kontroluje se pouze levý operand, který musí být Boolean
            if (left != DataType_Boolean)
                return INCOMPATIBLE_TYPES;
            *expression_datatype = DataType_Boolean;
        }
        break;

    case ArithmeticPart_Identifier:
        // vyhledá jméno v tabulce symbolů
        identifier = symtable_get(self->symtable, arithmetic->Identifier.name);
        // jméno neexistuje, nebo to není proměnná
        if (identifier == NULL || identifier->tag != Symbol_Variable) {
            return UNDEFINED_SEMANTICS;
        } // identifikátor existuje, výsledkem je datový typ proměnné
        *expression_datatype = variable_type(identifier);
        break;

    case ArithmeticPart_FunctionCall:
        // ověří, zda je jméno volané funkce v tabulce symbolů
        fun_call = symtable_get(self->symtable, arithmetic->FunctionCall.name);
        // jméno neexistuje, nebo neoznačuje funkci
        if ((fun_call == NULL) || (fun_call->tag != Symbol_FunctionSignature)) {

            return UNDEFINED_SEMANTICS;
        }

        // počet argumentů ve volání musí odpovídat počtu parametrů v signatuře
        int signature_argument_count = fun_call->FunctionSignature.args.length;
        int fun_call_argument_count = arithmetic->FunctionCall.arguments.length;
        if (signature_argument_count != fun_call_argument_count) {
            return INVALID_FUNCTION_ARGUMENTS;
        }
        // projde argumenty a zkontroluje, zda jejich typ odpovídá typu
        // parametru volané funkce
        for (int i = 0; i < fun_call_argument_count; i++) {
            // typ aktuálně kontrolovaného argumentu
            DataType argument_data_type;
            // argument může být výraz, proto se jeho typ určuje funkcí
            // expression_type()

            ArithmeticPart *argument_expression =
                arithmetic->FunctionCall.arguments.items[i].data_type;
            // argument je výraz
            if (argument_expression != NULL) {
                result = expression_type(self, argument_expression,
                                         &argument_data_type);

                if (result != 0) {
                    // chyba ve výrazu argumentu
                    return result;
                }
            } // argument je jméno proměnné
            else if (argument_expression == NULL) {
                // jméno se vyhledá v tabulce symbolů
                char *argument_name =
                    arithmetic->FunctionCall.arguments.items[i].name;
                Symbol *lookup_element = NULL;
                if (argument_name != NULL) {
                    lookup_element =
                        symtable_get(self->symtable, argument_name);
                }
                if ((lookup_element == NULL) ||
                    (lookup_element->tag != Symbol_Variable)) {
                    return UNDEFINED_SEMANTICS;
                }
                // zjistí datový typ proměnné použité jako argument
                argument_data_type = variable_type(lookup_element);
            }
            // typ argumentu musí být kompatibilní s typem parametru (povolena
            // konverze Int na Double)
            if (compare_datatypes(
                    *fun_call->FunctionSignature.args.items[i].data_type,
                    argument_data_type) != 0) {

                return INVALID_FUNCTION_ARGUMENTS;
            }
        }

        // typ volání funkce je její návratový typ
        *expression_datatype = fun_call->FunctionSignature.return_type;
        break;
    }

    return 0;
}

/**
 * @brief Zkontroluje jeden příkaz: výraz na pravé straně a případně definici či
 * přiřazení.
 *
 * Nejprve se určí a zkontroluje typ výrazu na pravé straně. Pokud příkaz nemá
 * levou stranu (samostatný výraz nebo volání funkce), kontrola tím končí. Jinak
 * se podle tagu levé strany zkontroluje definice proměnné nebo přiřazení do
 * existující proměnné.
 */
int statement_handling(Parser *self, AstPart statement) {
    DataType rightside_datatype;
    int result = 0;
    // zkontroluje výraz na pravé straně příkazu a určí jeho typ
    int value = expression_type(self, &statement.Statement.right_side,
                                &rightside_datatype);
    if (value != 0) {
        return value;
    }

    // příkaz bez levé strany, není co dalšího kontrolovat
    StatementLeftSide *ls = statement.Statement.left_side;
    if (ls == NULL) {
        return 0;
    }
    switch (statement.Statement.left_side->tag) {
    case StatementLeftSide_VariableDefinition:
        result = variable_definition_handling(
            self, statement.Statement.left_side, rightside_datatype);
        if (result != 0) {
            return result;
        }
        break;
    case StatementLeftSide_Identifier:
        result = variable_identifier_handling(
            self, statement.Statement.left_side, rightside_datatype);
        if (result != 0) {
            return result;
        }
        break;
    }
    return 0;
}

/**
 * @brief Zkontroluje cyklus `while`: podmínku a tělo cyklu.
 *
 * Podmínka musí mít typ Boolean. Tělo cyklu tvoří samostatný rozsah platnosti,
 * který se otevře před analýzou těla a vždy se uzavře po jejím skončení.
 */
int while_handling(Parser *self, AstPart condition) {
    // nejprve se zkontroluje podmínka cyklu pomocí expression_type()
    DataType response;
    int result = expression_type(self, &condition.While.condition->Arithmetic,
                                 &response);
    if (result != 0) {
        return result;
    }
    if (response != DataType_Boolean) {

        return INCOMPATIBLE_TYPES;
    }
    // otevře nový rozsah platnosti pro tělo cyklu
    if (symtable_enter_scope(self->symtable) != 0) {
        return INTERNAL_ERROR;
    }
    // poté se zkontroluje tělo cyklu
    result = analyze_ast(self, &condition.While.body);

    symtable_leave_scope(self->symtable);
    return result;
}

/**
 * @brief Zkontroluje příkaz `if` včetně větví `else` a `else if`.
 *
 * Podmínka musí mít typ Boolean. Každá větev tvoří samostatný rozsah platnosti,
 * který se otevře před analýzou větve a uzavře se přesně jednou po jejím
 * skončení. Větev `else if` se zpracuje rekurzivním voláním této funkce, která
 * si rozsahy spravuje sama.
 */
int if_handling(Parser *self, AstPart condition) {
    DataType response;
    // zkontroluje podmínku příkazu if pomocí expression_type()
    int result_if =
        expression_type(self, &condition.If.condition->Arithmetic, &response);
    if (result_if != 0) {
        return result_if;
    }
    if (response != DataType_Boolean) {

        return INCOMPATIBLE_TYPES;
    }

    // otevře rozsah platnosti pro větev then
    int result = symtable_enter_scope(self->symtable);
    if (result != 0) {
        return INTERNAL_ERROR;
    }
    result = analyze_ast(self, &condition.If.body);
    // rozsah se uzavře vždy přesně jednou, i když analýza větve skončila chybou
    symtable_leave_scope(self->symtable);
    if (result != 0) {
        return result;
    }
    // větev else, případně else if
    Else *else_statement = condition.If.else_statement;
    if (else_statement == NULL)
        return 0;

    // else if se zpracuje stejně jako if, stačí znovu zavolat if_handling()
    if (else_statement->tag == Else_ElseIf) {
        AstPart else_if_part;
        else_if_part.tag = If;
        else_if_part.If = *else_statement->ElseIf;
        return if_handling(self, else_if_part); // rozsahy si spravuje sám
    }

    // větev else má vlastní rozsah platnosti
    if (symtable_enter_scope(self->symtable) != 0)
        return INTERNAL_ERROR;
    result = analyze_ast(self, &else_statement->Else_Statement.body);
    symtable_leave_scope(self->symtable);
    return result;
}

/**
 * @brief Projde posloupnost částí AST a každou zkontroluje podle jejího tagu.
 *
 * Funkce je volána pro celý program i pro každý vnořený blok (tělo funkce,
 * větve `if`, tělo cyklu). Analýza končí první nalezenou chybou. Příkaz
 * `return` kontroluje přímo: musí ležet uvnitř funkce a typ jeho hodnoty musí
 * odpovídat návratovému typu funkce. Ve funkci s typem Unit.
 */
int analyze_ast(Parser *self, Ast *ast) {
    int result = 0;
    for (int i = 0; i < ast->length; i++) {
        switch (ast->parts[i].tag) {
        case Function:
            // pokud funkce vrátí nenulový kód, analýza se ukončí a kód se vrátí
            // volajícímu
            result = function_handling(self, ast->parts[i]);
            if (result != 0) {
                return result;
            }

            break;
        case Import:
            // strcmp vrací 0, pokud se oba řetězce shodují
            if (strcmp(ast->parts[i].Import.name, "ifj26.*") != 0) {
                return SYNTACTIC_ANALYSIS_ERROR;
            }
            break;

        case Statement:
            result = statement_handling(self, ast->parts[i]);
            if (result != 0) {
                return result;
            }
            break;
        case Return:
            // return musí ležet v těle funkce, protože se zde kontroluje typ
            // vracené hodnoty
            if (current_function.body_indicator != 1) {
                return OTHER_SEMANTIC_ERROR;
            }
            DataType returning_datatype;
            // typ vracené hodnoty určí expression_type()
            result = expression_type(self, &ast->parts[i].Return.expression,
                                     &returning_datatype);
            if (result != 0) {
                // chyba ve vracené hodnotě
                return result;
            }
            // samostatný return parser zapisuje jako ArithmeticPart_Unit; ve
            // funkci s typem Unit se vracená hodnota zahazuje, takže se typ
            // nekontroluje
            if ((current_function.current_function_datatype != DataType_Unit) &&
                (compare_datatypes(current_function.current_function_datatype,
                                   returning_datatype) != 0)) {
                return INCOMPATIBLE_TYPES;
            }

            break;
        case While:
            result = while_handling(self, ast->parts[i]);
            if (result != 0) {
                return result;
            }
            break;
        case If:
            result = if_handling(self, ast->parts[i]);
            if (result != 0) {
                return result;
            }
            break;
        }
    }

    return 0; // vše proběhlo v pořádku
}

/** @} */
