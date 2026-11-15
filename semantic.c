// TODO after Dominik handles it's dynamics
/*int function_call(AstPart call) {
    // itterate over arguments of the funciton, look up their data type and comapre it to
    their data
    // type
    for (int i = 0; i < function.Function.signature.args->length; i++) {
        function_sig = hashtable.get(function_call.name);
        if function_sig.args.length != function_call.args.length { return 1}
        for arg in function_call.args {
                if function_sig
                    [arg] != fn_call[arg].type{return 1}
            }
            }
    return 0;
    }*/
// strdup
#define _POSIX_C_SOURCE 200809L

#include "semantic.h"
#include "errors.h"
#include "hashtable.h" //to look up variable attributes
#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h> //compare import with it's correct form
//  function for decieding data type from a left side in HT
static DataType variable_type(HashtableEntry *entry) {
    // value of vriable datatype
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
// from parser call a function for counting @main and evaluate it
int semantic_parse(Parser *self) {
    if (self->main_found != 1) {
        fprintf(stderr, "Main checking failed\n");
        return 1; // error - there should be only one main
    }
    return 0;
}

static int function_handling(Parser *self, AstPart function) {
    // Go over signature and check if it's main
    if ((function.Function.signature.is_main == 1) &&
        ((function.Function.signature.args.length != 0) ||
         (function.Function.signature.return_type != DataType_Unit))) {
        fprintf(stderr, "error - main does have parameters or does not return Unit\n");

        return 1; // error - main does have parameters or does not return Unit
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
            return 1; // malloc error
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
            return 1;
        }
        hashtable_insert(&self->hash_table, element);
    }

    //  Function or main function are valid so enter function body
    //  Go over funciton body and analyze each tag
    if (analyze_ast(self, &function.Function.body) != 0) {
        return 1; // body returned an error
    }
    return 0; // no errors in the body and in the function itself
}

// function that handles VariableDefinition in statements and returns results of comparison
// between right and left side of the statement
static int define_variable(Parser *self, StatementLeftSide *definition,
                           DataType rightside_datatype) {
    // If there is None on the left side, then find out and compare the types
    if (definition->VariableDefinition.data_type != NULL) {
        DataType left_side_datatype = *definition->VariableDefinition.data_type;
        if (left_side_datatype != rightside_datatype) {
            return INCOMPATIBLE_TYPES;
        }
    }
    // now we look at the the variable name and conclude if it is in HT
    long index;
    // find out if it is in HT
    HashtableEntry *lookup_element =
        hashtable_get(&self->hash_table, definition->VariableDefinition.name, &index);
    //  if it is in HT, has tag Variable in HT, we check the indent of the element already in HT
    //  with ours and if that is matching then there is an error
    if (lookup_element != NULL &&
        (lookup_element->tag == HashtableEntry_Variable &&
         lookup_element->Variable.indent == definition->VariableDefinition.indent)) {
        fprintf(stdout, "Redefinition of variable %s\n", definition->VariableDefinition.name);
        return REDEFINED_SEMANTICS;
    }
    // if not we insert it with the new indent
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

// function that handles VariableIdentifier in statements and returns results of comparison
// between right and left side of the statement

static int assign_variable(Parser *self, StatementLeftSide *identication,
                           DataType rightside_datatype) {
    // now we look at the the variable name and conclude if it is in HT
    long index;
    // find out if it is in HT
    HashtableEntry *entry =
        hashtable_get(&self->hash_table, identication->VariableDefinition.name, &index);
    // if NO, then there is a UNDEFINED_SEMANTICS
    // if it is not in HT or is but has different tag then error
    if (entry == NULL || entry->tag != HashtableEntry_Variable) {
        return UNDEFINED_SEMANTICS;
    }
    // in function_handling we set thier mut to 0
    if (entry->Variable.mut != 1) {
        return WRITE_TO_IMMUTABLE;
    }
    if (variable_type(entry) != rightside_datatype) {
        return INCOMPATIBLE_TYPES;
    }
    return 0;
}
// statement evaluation
int statement_handling(Parser *self, AstPart statement) { return 0; }

// Function which geos over vector of parsed elements and determines their tag
int analyze_ast(Parser *self, Ast *ast) {
    for (int i = 0; i < ast->length; i++) {
        switch (ast->parts[i].tag) {
        case Function:
            // if the function returns non-zero value the condition will pass and it will return
            // 0
            if (function_handling(self, ast->parts[i])) {
                fprintf(stdout,
                        "error in the body or directly in function definition/declaration\n");

                return 1; // error in the body or directly in function definition/declaration
            }

            break;
        case Import:
            // strcmp returns 0 if both strings are the same
            if (strcmp(ast->parts[i].Import.name, "ifj26.*") != 0) {
                fprintf(stderr, "Import string should be  ifj26.* \n");
                return 1;
            }
            break;
            // Might as well delete it entirely since i never really call the variable tag in my
            // code or in parser. Statement has only right and left side
            /*case Variable:
            if (variable_handling(self, ast->parts[i]) == NULL) {
                return 1; // left side has a problem
            }
            break;*/
        case While:
            break;
        case Statement:
            // when  I have None on my left side in case " 5 " then I just check "are you None"
            // and if so i do not call variable handling i just skip it
            break;
        case Arithmetic:
            break;
        case If:
            break;
        }
    }
    return 0; // if it all works out
}
