
#include "semantic.h"
#include "symtable.h"
#define _POSIX_C_SOURCE 200809L

#include "errors.h"
#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h> //compare import with it's correct form
//-------------------------------------------------------------------------------------------------
#define FAIL(code, ...)                                                                            \
    do {                                                                                           \
        fprintf(stderr, "[%s:%d] ", __FILE__, __LINE__);                                           \
        fprintf(stderr, __VA_ARGS__);                                                              \
        fputc('\n', stderr);                                                                       \
        return (code);                                                                             \
    } while (0)

static const char *data_type_name(DataType t) {
    switch (t) {
    case DataType_Any:
        return "Any";
    case DataType_Int:
        return "Int";
    case DataType_String:
        return "String";
    case DataType_Double:
        return "Double";
    case DataType_Unit:
        return "Unit";
        // REMOVE AFTERWARDS
    case DataType_Boolean:
        return "Boolean";
    }
    return "<garbage>";
} //-------------------------------------------------------------------------------------------------
// helper function which checks the name of function call for built in functions
static int built_in_functions(char *function_name) {
    if (function_name == NULL) {
        return 0;
    }
    return strcmp(function_name, "print") == 0 || strcmp(function_name, "readLine") == 0 ||
           strcmp(function_name, "readInt") == 0 || strcmp(function_name, "readDouble") == 0 ||
           strcmp(function_name, "toStr") == 0 || strcmp(function_name, "toInt") == 0 ||
           strcmp(function_name, "strLength") == 0 || strcmp(function_name, "subStr") == 0 ||
           strcmp(function_name, "ord") == 0 || strcmp(function_name, "chr") == 0;
}
// since I can not find out the return type of function in which Return is as a element in
// function body I have to create this struct which will save the type of function I enter there
// are no nested functions so there can be only one active function at the time if i would not
// have that checkmark i would not return right datatype when "return" line occours
static struct {
    // am I currently analyzing the inside of a function?
    int body_indicator;
    DataType current_function_datatype;
} current_function;
// for main count global variable so it won't get overwritten
int main_count = 0;
// Helper function: Double variable should accept Int value
int compare_datatypes(DataType left_side_target, DataType right_side_value) {
    // for print, toStr ...
    if ((left_side_target == DataType_Any) || (right_side_value == DataType_Any)) {
        return 0;
    }
    // actuall comparison
    if (left_side_target == right_side_value) {
        return 0;
    }
    // conversion
    if ((left_side_target == DataType_Double) && (right_side_value == DataType_Int)) {
        return 0;
    }
    return INCOMPATIBLE_TYPES;
}
static int function_handling(Parser *self, AstPart function) {
    // Go over signature and check if it's main
    if ((function.Function.signature.is_main == 1) &&
        ((function.Function.signature.args.length != 0) ||
         (function.Function.signature.return_type != DataType_Unit))) {
        fprintf(stderr, "Main function or funciton declaration error\n");
        return INVALID_FUNCTION_ARGUMENTS;
    }

    // create scope
    if (symtable_enter_scope(self->symtable) != 0) {
        return INTERNAL_ERROR;
    }
    // for every parameter of the function create an element in symbol table and insert
    for (int i = 0; i < function.Function.signature.args.length; i++) {
        FunctionSignatureArgument *source = &function.Function.signature.args.items[i];
        // element pointer is allocated as element of the  hash table and I insert it
        Symbol *element = malloc(sizeof(Symbol));
        if (element == NULL) {
            return INTERNAL_ERROR;
        }
        element->tag = Symbol_Variable;
        element->Variable.mut = 0;
        element->Variable.name = strdup(source->name);
        if (element->Variable.name == NULL ||
            create_unknown_variable_data_type(source->data_type, &element->Variable.data_type)) {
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
    // store current function datatype and set body_indicator to 1 since I enter a function body
    current_function.body_indicator = 1;
    current_function.current_function_datatype = function.Function.signature.return_type;
    //   Go over funciton body and analyze each tag
    int result = analyze_ast(self, &function.Function.body);
    // decremenet after leaving function body
    current_function.body_indicator--;

    if (result != 0) {
        return result; // body returned specific error code
    }
    // this should store lenght of function body as well as it's last item
    int body_lenght = function.Function.body.length;
    DataType return_type_last_item = DataType_Unit;
    DataType declared_return_type = function.Function.signature.return_type;
    // does the function declare Unit?
    int already_checked = (declared_return_type == DataType_Unit);

    if (body_lenght > 0) {
        AstPart *ls = &function.Function.body.parts[body_lenght - 1];
        switch (ls->tag) {
            // just 'a' or '1'/'3.14' on a line
        case Arithmetic:
            int value = expression_type(self, &ls->Arithmetic, &return_type_last_item);
            if (value != 0) {
                return value;
            }
            break;
        case Return:
            // nothing to check, it was done by Return case in analyze_ast
            already_checked = 1;
            break;
        case Statement:
            if (ls->Statement.left_side == NULL) {
                // calling function that checks the expression on the right side of the statement
                int value =
                    expression_type(self, &ls->Statement.right_side, &return_type_last_item);
                if (value != 0) {
                    return value;
                }
            }
            break;
        case If:
            // skipping for now since it's not implemented yet
            already_checked = 1;
            break;
        case While: // Unit
            break;
        }
    }
    if ((compare_datatypes(declared_return_type, return_type_last_item) != 0) &&
        (already_checked != 1)) {
        FAIL(INCOMPATIBLE_TYPES, "function %s returns %s, but its body ends with %s",
             function.Function.signature.name, data_type_name(declared_return_type),
             data_type_name(return_type_last_item));

        return INCOMPATIBLE_TYPES;
    }
    symtable_leave_scope(self->symtable);

    return 0; // no errors in the body or in the function itself
}

// function that handles VariableDefinition in statements and returns results of comparison
// between right and left side of the statement
static int variable_definition_handling(Parser *self, StatementLeftSide *definition,
                                        DataType right_side_datatype) {
    // type the new variable gets when storing to symbol table
    DataType variable_datatype = right_side_datatype;
    // no data type was written in the definition: return <exp>, printf(..), m+1,var result = 1
    if (definition->VariableDefinition.data_type != NULL) {
        DataType left_side_datatype = *definition->VariableDefinition.data_type;
        if (compare_datatypes(left_side_datatype, right_side_datatype) != 0) {
            FAIL(INCOMPATIBLE_TYPES, "left is %s, right is %s", data_type_name(left_side_datatype),
                 data_type_name(right_side_datatype));
            return INCOMPATIBLE_TYPES;
        }
        // var beno: Double = 1 -> if i would store the variable with right_side_datatype
        // datatype, I would downgrade Double to Int. Instead I store Double, which already
        // exists
        variable_datatype = left_side_datatype;
    }
    // now we look at the the variable name and conclude if it is in HT
    Symbol *lookup_element = symtable_get(self->symtable, definition->VariableDefinition.name);
    //  if it is in HT, has tag Variable in HT, we check the indent of the element already in HT
    //  with ours and if that is matching then there is the same instance in HT already
    if ((lookup_element != NULL) && (lookup_element->tag == Symbol_Variable)) {
        fprintf(stderr, "Here is the problem with redef. Variable name is %s\n",
                lookup_element->Variable.name);
        return REDEFINED_SEMANTICS;
    }
    // if not we insert it with the it's data
    Symbol *entry = malloc(sizeof(Symbol));
    if (entry == NULL) {
        return INTERNAL_ERROR;
    }
    entry->tag = Symbol_Variable;
    entry->Variable.mut = definition->VariableDefinition.mutability;
    entry->Variable.name =
        strdup(definition->VariableDefinition.name); // name is a copy, never a pointer to AST
    // if the variable does not have type yet, it inherits it from the right side
    if (entry->Variable.name == NULL ||
        create_unknown_variable_data_type(&variable_datatype, &entry->Variable.data_type) != 0) {
        free(entry->Variable.name);
        free(entry);
        return INTERNAL_ERROR;
    }
    symtable_insert(self->symtable, entry);
    return 0;
}

// Helper function : decieding data type from a left side in HT
static DataType variable_type(Symbol *entry) {
    // value of variable datatype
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
    }
    return DataType_Any;
}
// function that handles VariableIdentifier in statements and returns results of comparison
// between right and left side of the statement
static int variable_identifier_handling(Parser *self, StatementLeftSide *identication,
                                        DataType right_side_datatype) {
    // now we look at the the variable name and conclude if it is in HT
    Symbol *entry = symtable_get(self->symtable, identication->Identifier.name);
    // if it is not in HT or is but has different tag then error
    if (entry == NULL || entry->tag != Symbol_Variable) {
        FAIL(UNDEFINED_SEMANTICS, "Variable identifier ' %s ' not in HT\n",
             identication->Identifier.name);
        return UNDEFINED_SEMANTICS;
    }
    // var val handling
    //  in function_handling we set thier mut to 0
    if (entry->Variable.mut != 1) {
        return WRITE_TO_IMMUTABLE;
    }
    // store data type of the left side to variable and let it check implicit conversion
    DataType left_side_datatype = variable_type(entry);
    if ((left_side_datatype != right_side_datatype) &&
        (compare_datatypes(left_side_datatype, right_side_datatype) != 0)) {
        FAIL(INCOMPATIBLE_TYPES, "right is %s ", data_type_name(right_side_datatype));
        return INCOMPATIBLE_TYPES;
    }
    return 0;
}

// this function goes through the right side of the statement
// it returns 0 if all went well or error code values. It also indireclty returns modified
// pointer with value of right side expression datatype
int expression_type(Parser *self, ArithmeticPart *arithmetic, DataType *expression_datatype) {
    int result = 0;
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
        // i have to run operation recursion and get data type on the right side and then on the
        // left side of the expression
        // then i compare them together, see if the type is compatible and return type of
        // expression
        DataType left, right;
        // I call the funciton one more time to go over operation left side
        result = expression_type(self, arithmetic->Operation.right_side, &right);
        if (result != 0) {
            return result;
        }
        result = expression_type(self, arithmetic->Operation.left_side, &left);
        if (result != 0) {
            return result;
        }

        if (compare_datatypes(left, right)) {
            FAIL(INCOMPATIBLE_TYPES, "left is %s, right is %s", data_type_name(left),
                 data_type_name(right));
            fprintf(stderr, "type mismatch: left is %s, right is %s\n", data_type_name(left),
                    data_type_name(right));
            return INCOMPATIBLE_TYPES;
        }
        // for every of these operations applies one rule
        switch (arithmetic->Operation.operation) {
        case Operation_Addition:
            if ((compare_datatypes(left, right) != 0) && (left != DataType_String)) {
                FAIL(INCOMPATIBLE_TYPES, "left is %s, right is %s", data_type_name(left),
                     data_type_name(right));
                return INCOMPATIBLE_TYPES;
            }
            *expression_datatype = left;

            break;
        case Operation_Subtraction:
        case Operation_Multiplication:
        case Operation_Division:
            // only Int or Double data type can have these operations
            if (compare_datatypes(left, right) != 0) {
                FAIL(INCOMPATIBLE_TYPES, "left is %s, right is %s", data_type_name(left),
                     data_type_name(right));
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
            // only Int or Double data type can have these operations
            if (left != DataType_Int && left != DataType_Double)
                return INCOMPATIBLE_TYPES;
            // the operation itself is of boolean data type so i should return bool
            *expression_datatype = DataType_Boolean;
            break;
        case Operation_And:
        case Operation_Or:
            if (left != DataType_Boolean)
                return INCOMPATIBLE_TYPES;
            *expression_datatype = DataType_Boolean;
        }
        break;

    case ArithmeticPart_Identifier:
        // look up name, if its in HT continue
        Symbol *identifier = symtable_get(self->symtable, arithmetic->Identifier.name);
        // if it is not in HT or is but has different tag then error
        if (identifier == NULL || identifier->tag != Symbol_Variable) {
            FAIL(UNDEFINED_SEMANTICS, " ' %s ' in arithmetic part not in HT\n",
                 arithmetic->Identifier.name);
            return UNDEFINED_SEMANTICS;
        } // if the identifier is in the HT then we return data type of identifier
        *expression_datatype = variable_type(identifier);
        break;

    case ArithmeticPart_FunctionCall:
        // checks if the name of function call is in Symbol Table
        Symbol *fun_call = symtable_get(self->symtable, arithmetic->FunctionCall.name);
        // if the name is not in symbol table or it is but has different purpouse then it's an error
        if ((fun_call == NULL) || (fun_call->tag != Symbol_FunctionSignature)) {
            FAIL(UNDEFINED_SEMANTICS,
                 "Function call %s either does not exist in HT or it does but has different tag",
                 fun_call->FunctionCall.name);
            return UNDEFINED_SEMANTICS;
        }

        // if(built_in_functions(arithmetic->FunctionCall.name)){}

        int signature_argument_count = fun_call->FunctionSignature.args.length;
        int fun_call_argument_count = arithmetic->FunctionCall.arguments.length;
        if (signature_argument_count != fun_call_argument_count) {
            return INVALID_FUNCTION_ARGUMENTS;
        }
        // go over arguments of the function and check if their type matches the type of
        // function it is callin'
        for (int i = 0; i < fun_call_argument_count; i++) {
            // function call argument data type to store
            DataType argument_data_type;
            // we can pass expression as argument so I have to check if datatype of expression
            // matches the one in definition

            ArithmeticPart *argument_expression =
                arithmetic->FunctionCall.arguments.items[i].data_type;
            // argument is correct
            if (argument_expression != NULL) {
                result = expression_type(self, argument_expression, &argument_data_type);

                if (result != 0) {
                    // error occoured in argument expression
                    return result;
                }
            } // argument is some type of variable or function call again
            else if (argument_expression == NULL) {
                // try to find it in ST
                char *argument_name = arithmetic->FunctionCall.arguments.items[i].name;
                Symbol *lookup_element = NULL;
                if (argument_name != NULL) {
                    lookup_element = symtable_get(self->symtable, argument_name);
                }
                if ((lookup_element == NULL) || (lookup_element->tag != Symbol_Variable)) {
                    FAIL(UNDEFINED_SEMANTICS,
                         "call to %s: argument %d ('%s') is not a defined variable",
                         arithmetic->FunctionCall.name, i + 1,
                         arithmetic->FunctionCall.arguments.items[i].name);
                    return UNDEFINED_SEMANTICS;
                }
                // find out what datatype does variable in argument have
                argument_data_type = variable_type(lookup_element);
            }
            ////////
            // checking if the types match
            if (compare_datatypes(*fun_call->FunctionSignature.args.items[i].data_type,
                                  argument_data_type) != 0) {
                FAIL(INVALID_FUNCTION_ARGUMENTS, "call to %s: argument %d is %s, expected %s",
                     arithmetic->FunctionCall.name, i + 1, data_type_name(argument_data_type),
                     data_type_name(*fun_call->FunctionSignature.args.items[i].data_type));
                return INVALID_FUNCTION_ARGUMENTS;
            }
        }

        *expression_datatype = fun_call->FunctionSignature.return_type;
        break;
    }

    return 0;
}

// statement evaluation
int statement_handling(Parser *self, AstPart statement) {
    DataType rightside_datatype;
    int result = 0;
    // calling function that checks the expression on the right side of the statement
    int value = expression_type(self, &statement.Statement.right_side, &rightside_datatype);
    if (value != 0) {
        return value;
    }

    // check if left side is None
    StatementLeftSide *ls = statement.Statement.left_side;
    if (ls == NULL) {
        return 0;
    }
    switch (statement.Statement.left_side->tag) {
    case StatementLeftSide_VariableDefinition:
        result =
            variable_definition_handling(self, statement.Statement.left_side, rightside_datatype);
        if (result != 0) {
            return result;
        }
        break;
    case StatementLeftSide_Identifier:
        result =
            variable_identifier_handling(self, statement.Statement.left_side, rightside_datatype);
        if (result != 0) {
            return result;
        }
        break;
    }
    return 0;
}
// Function should hande while statements
int while_handling(Parser *self, AstPart condition) {
    // first check condition of while, specifically Operation and run expression_type check
    DataType response;
    int result = expression_type(self, &condition.While.condition->Arithmetic, &response);
    if (result != 0) {
        return result;
    }
    if (response != DataType_Boolean) {
        FAIL(INCOMPATIBLE_TYPES, "while condition must be Boolean, got %s",
             data_type_name(response));
        return INCOMPATIBLE_TYPES;
    }
    // create scope
    if (symtable_enter_scope(self->symtable) != 0) {
        return INTERNAL_ERROR;
    }
    // ten check while body
    result = analyze_ast(self, &condition.While.body);

    symtable_leave_scope(self->symtable);
    return result;
}

int if_handling(Parser *self, AstPart condition) {
    DataType response;
    // check condition of if statement - run expression_type
    int result_if = expression_type(self, &condition.If.condition->Arithmetic, &response);
    if (result_if != 0) {
        return result_if;
    }
    if (response != DataType_Boolean) {
        FAIL(INCOMPATIBLE_TYPES, "If condition must be Boolean, got %s", data_type_name(response));
        return INCOMPATIBLE_TYPES;
    }
    if (symtable_enter_scope(self->symtable) != 0) {
        return INTERNAL_ERROR;
    }
    // enter If body
    int result = analyze_ast(self, &condition.If.body);
    // else if the same as if so i just need to call if_handling again
    if (result != 0) {
        symtable_leave_scope(self->symtable);
        return result;
    }
    // handle else and else if
    if (condition.If.else_statement != NULL) {
        Else *else_statement = condition.If.else_statement;
        // Else if
        if (else_statement->tag == Else_ElseIf) {
            AstPart else_if_part;
            // assign Ifstatement  to pass valid if handling
            else_if_part.tag = If;
            else_if_part.If = *else_statement->ElseIf;
            // recursive call for elsif branch
            int else_result = if_handling(self, else_if_part);
            if (else_result != 0) {
                symtable_leave_scope(self->symtable);
                return else_result;
            }
        } else {
            // check scope validity
            if (symtable_enter_scope(self->symtable) != 0) {
                symtable_leave_scope(self->symtable);
                return INTERNAL_ERROR;
            }
            // this is different than before, I have to manually set analysis of else body

            int else_result = analyze_ast(self, &else_statement->Else_Statement.body);
            // symtable_leave_scope(self->symtable); MBY PROBLEM
            if (else_result != 0) {
                symtable_leave_scope(self->symtable);
                return else_result;
            }
        }
    }

    symtable_leave_scope(self->symtable);
    return result;
}

// Function which geos over vector of parsed elements and determines their tag
int analyze_ast(Parser *self, Ast *ast) {
    int result = 0;
    for (int i = 0; i < ast->length; i++) {
        switch (ast->parts[i].tag) {
        case Function:
            // if function returns non-zero value the condition will pass and it will return
            // 0

            result = function_handling(self, ast->parts[i]);
            if (result != 0) {
                fprintf(stderr, "error in function  %s - %i \n",
                        ast->parts[i].Function.signature.name, result);
                return result;
            }
            if (ast->parts[i].Function.signature.is_main == 1) {
                if (main_count >= 1) {
                    return REDEFINED_SEMANTICS;
                }
                main_count++;
            }
            break;
        case Import:
            // strcmp returns 0 if both strings are the same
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
            // I want to be in body when I am here since this checks return datatype
            // conditions
            if (current_function.body_indicator != 1) {
                return OTHER_SEMANTIC_ERROR;
            }
            DataType returning_datatype;
            // let the expression_type check the type of the data type I am returning
            result = expression_type(self, &ast->parts[i].Return.expression, &returning_datatype);
            if (result != 0) {
                // something went wrong inside expression
                return result;
            }
            // parser handles "return" line as ArithmeticPart_Unit
            if ((current_function.current_function_datatype != DataType_Unit) &&
                (compare_datatypes(current_function.current_function_datatype,
                                   returning_datatype) != 0)) {
                FAIL(INCOMPATIBLE_TYPES, "return: function returns %s, got %s",
                     data_type_name(current_function.current_function_datatype),
                     data_type_name(returning_datatype));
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

    return 0; // if it all works out
}
