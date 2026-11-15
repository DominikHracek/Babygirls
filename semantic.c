// strdup
#define _POSIX_C_SOURCE 200809L

#include "semantic.h"
#include "errors.h"
#include "hashtable.h" //to look up variable attributes
#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h> //compare import with it's correct form

// from parser call a function for counting @main and evaluate it
int semantic_parse(Parser *self) {
    if (self->main_found != 1) {
        return UNDEFINED_SEMANTICS;
    }
    return 0;
}

static int function_handling(Parser *self, AstPart function) {
    // Go over signature and check if it's main
    if ((function.Function.signature.is_main == 1) &&
        ((function.Function.signature.args.length != 0) ||
         (function.Function.signature.return_type != DataType_Unit))) {
        fprintf(stderr, "error - main does have parameters or does not return Unit\n");

        return INVALID_FUNCTION_ARGUMENTS;
    }

    // for every parameter of the function i create a element and store its attributes
    // so when i encounter it inside scope i will ask wether the variable was inserted hash
    // table already and if they are then it's a success and I call
    // Variable/FunctionCall/functionSignature
    // element pointer is allocated as element of the  hash table and I insert it
    for (int i = 0; i < function.Function.signature.args.length; i++) {
        FunctionSignatureArgument *source = &function.Function.signature.args.items[i];

        // element pointer is allocated as element of the  hash table and I insert it
        HashtableEntry *element = malloc(sizeof(HashtableEntry));
        if (element == NULL) {
            fprintf(stderr, "Error allocting vector elemenet\n");
            return INTERNAL_ERROR;
        }
        element->tag = HashtableEntry_Variable;
        element->Variable.mut = 0;
        element->Variable.indent = (short)(function.Function.signature.indent + 1);
        element->Variable.name = strdup(source->name);
        if (element->Variable.name == NULL) {
            create_unknown_variable_data_type(source->data_type, &element->Variable.data_type);
            free(element->Variable.name);
            free(element);
            fprintf(stdout, "Name of the parameter in argument is NULL\n");
            return INVALID_FUNCTION_ARGUMENTS;
        }
        hashtable_insert(&self->hash_table, element);
    }

    //  Function or main function are valid so enter function body
    //  Go over funciton body and analyze each tag
    int result = analyze_ast(self, &function.Function.body);
    if (result != 0) {
        return result; // body returned specific error code
    }
    return 0; // no errors in the body and in the function itself
}

// function that handles VariableDefinition in statements and returns results of comparison
// between right and left side of the statement
static int variable_definition_handling(Parser *self, StatementLeftSide *definition,
                                        DataType rightside_datatype) {
    // no data type was written in the definition: return <exp>, printf(..), m+1,var result = 1
    if (definition->VariableDefinition.data_type != NULL) {
        DataType left_side_datatype = *definition->VariableDefinition.data_type;
        if (left_side_datatype != rightside_datatype) {
            return INCOMPATIBLE_TYPES;
        }
    }
    // now we look at the the variable name and conclude if it is in HT
    long index;
    HashtableEntry *lookup_element =
        hashtable_get(&self->hash_table, definition->VariableDefinition.name, &index);
    //  if it is in HT, has tag Variable in HT, we check the indent of the element already in HT
    //  with ours and if that is matching then there is the same instance in HT already
    if (lookup_element != NULL &&
        (lookup_element->tag == HashtableEntry_Variable &&
         lookup_element->Variable.indent == definition->VariableDefinition.indent)) {
        return REDEFINED_SEMANTICS;
    }
    // if not we insert it with the it's data
    HashtableEntry *entry = malloc(sizeof(HashtableEntry));
    if (entry == NULL) {
        return INTERNAL_ERROR;
    }
    entry->tag = HashtableEntry_Variable;
    entry->Variable.mut = definition->VariableDefinition.mutability;
    entry->Variable.indent = definition->VariableDefinition.indent;
    entry->Variable.name =
        strdup(definition->VariableDefinition.name); // name is a copy, never a pointer to AST
    // if the variable does not have type yet, it inherits it from the right side
    if (entry->Variable.name == NULL ||
        create_unknown_variable_data_type(&rightside_datatype, &entry->Variable.data_type) != 0) {
        free(entry->Variable.name);
        free(entry);
        return INTERNAL_ERROR;
    }
    hashtable_insert(&self->hash_table, entry);
    return 0;
}

//  function for decieding data type from a left side in HT
static DataType variable_type(HashtableEntry *entry) {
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
                                        DataType rightside_datatype) {
    // now we look at the the variable name and conclude if it is in HT
    long index;
    HashtableEntry *entry =
        hashtable_get(&self->hash_table, identication->VariableDefinition.name, &index);
    // if it is not in HT or is but has different tag then error
    if (entry == NULL || entry->tag != HashtableEntry_Variable) {
        return UNDEFINED_SEMANTICS;
    }
    // var val handling
    //  in function_handling we set thier mut to 0
    if (entry->Variable.mut != 1) {
        return WRITE_TO_IMMUTABLE;
    }
    if (variable_type(entry) != rightside_datatype) {
        return INCOMPATIBLE_TYPES;
    }
    return 0;
}

// this function goes through the right side of the statement
// it returns 0 if all went well or error code values. It also indireclty returns modified pointer
// with value of right side expression datatype
int expression_type(Parser *self, ArithmeticPart *arithmetic, DataType *expression_datatype) {
    int result = 0;
    switch (arithmetic->tag) {
    case ArithmeticPart_Int:
        *expression_datatype = DataType_Int;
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
        // then i compare them together, see if the type is compatible and return type of expression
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
        // TODO COMPARE FUNCTION FOR TYPE CONVERSION
        if (left != right) {
            return INCOMPATIBLE_TYPES;
        }
        // for every of these operations applies one rule
        switch (arithmetic->Operation.operation) {
        case Operation_Addition:
        case Operation_Subtraction:
        case Operation_Multiplication:
        case Operation_Division:
            // only Int or Double data type can have these operations
            if ((left != DataType_Int) && (left != DataType_Double)) {
                return INCOMPATIBLE_TYPES;
            }
            *expression_datatype = left;
            break;
            /*case Operation_Less:
        case Operation_LessEqual:
        case Operation_Greater:
        case Operation_GreaterEqual:
        case Operation_Equal:
        case Operation_NotEqual:
            // only Int or Double data type can have these operations
            if (left != DataType_Int && left != DataType_Double)
                return INCOMPATIBLE_TYPES;
            // the operation itself is of boolean data type so i should return bool
            *expression_datatype = DataType_Bool;
            break;
        case Operation_And:
        case Operation_Or:
            if (left != DataType_Bool)
                return INCOMPATIBLE_TYPES;
            *expression_datatype = DataType_Bool;*/
        }
        break;

    case ArithmeticPart_Identifier:
        // look up name, if its in HT continue
        long index = 0;
        HashtableEntry *entry =
            hashtable_get(&self->hash_table, arithmetic->Identifier.name, &index);
        // if it is not in HT or is but has different tag then error
        if (entry == NULL || entry->tag != HashtableEntry_Variable) {
            return UNDEFINED_SEMANTICS;
        } // if the identifier is in the HT then we return data type of identifier
        *expression_datatype = variable_type(entry);
        break;
        //========================================================================================

    case ArithmeticPart_FunctionCall:
        // let it slide for now
        break;
        //========================================================================================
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
// Function which geos over vector of parsed elements and determines their tag
int analyze_ast(Parser *self, Ast *ast) {
    int result = 0;
    for (int i = 0; i < ast->length; i++) {
        switch (ast->parts[i].tag) {
        case Function:
            // if the function returns non-zero value the condition will pass and it will return
            // 0
            result = function_handling(self, ast->parts[i]);
            if (result != 0) {

                return result; // error in the body or directly in function definition/declaration
            }
            break;
        case Import:
            // strcmp returns 0 if both strings are the same
            if (strcmp(ast->parts[i].Import.name, "ifj26.*") != 0) {
                return UNDEFINED_SEMANTICS;
            }
            break;

        case While:
            break;
        case Statement:
            result = statement_handling(self, ast->parts[i]);
            if (result != 0) {
                return 1;
            }
            break;

        case If:
            break;
        }
    }
    return 0; // if it all works out
}
