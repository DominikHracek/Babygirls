// strdup
#define _POSIX_C_SOURCE 200809L

#include "semantic.h"
#include "hashtable.h" //to look up variable attributes
#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h> //compare import with it's correct form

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

    // when function is defined with parameters, i have to make sure that when it is called in the
    // program (hence the name function call) i can compare types of those paramters, their count,
    // the actuall name that they belong to and the return type of the function. I want to be able
    // to check these data when someone calls this function.
    HashtableEntry *function_signature_data = malloc(sizeof(HashtableEntry));
    if (function_signature_data == NULL) {
        fprintf(stderr, "Error allocting vector function_signature_data\n");
        return 1; // malloc error
    }
    function_signature_data->tag = HashtableEntry_FunctionSignature;
    function_signature_data->FunctionSignature.is_main = function.Function.signature.is_main;
    function_signature_data->FunctionSignature.indent = function.Function.signature.indent;
    function_signature_data->FunctionSignature.return_type =
        function.Function.signature.return_type;
    function_signature_data->FunctionSignature.arguments.items = NULL;
    function_signature_data->FunctionSignature.arguments.length = 0;
    function_signature_data->FunctionSignature.arguments.capacity = 0;
    // The tag let's me know what type of element is it
    function_signature_data->FunctionSignature.name = strdup(function.Function.signature.name);
    if (function_signature_data->FunctionSignature.name == NULL) {
        fprintf(stderr, "Error allocting function name\n");
        free_hashtable_entry(function_signature_data);
        return 1; // malloc error
    }

    // for every parameter of the function i create a element and store its attributes
    // so when i encounter it inside scope i will ask wether the variable was inserted hash
    // table already and if they are then it's a success and I call
    // Variable/FunctionCall/functionSignature
    // element pointer is allocated as element of the  hash table and I insert it
    for (int i = 0; i < function.Function.signature.args.length; i++) {
        FunctionSignatureArgument *source = &function.Function.signature.args.items[i];

        FunctionSignatureArgument argument;
        argument.name = NULL;
        argument.data_type = malloc(sizeof(DataType));
        if (argument.data_type == NULL) {
            fprintf(stderr, "Error allocting argument data type\n");
            free_hashtable_entry(function_signature_data);
            return 1; // malloc error
        }
        *argument.data_type = *source->data_type;
        if (function_signature_arguments_push(&function_signature_data->FunctionSignature.arguments,
                                              argument) != 0) {
            fprintf(stderr, "Error pushing argument\n");
            free(argument.data_type);
            free_hashtable_entry(function_signature_data);
            return 1; // malloc error
        }

        // element pointer is allocated as element of the  hash table and I insert it
        HashtableEntry *element = malloc(sizeof(HashtableEntry));
        if (element == NULL) {
            fprintf(stderr, "Error allocting vector elemenet\n");
            free_hashtable_entry(function_signature_data);
            return 1; // malloc error
        }
        element->tag = HashtableEntry_Variable;
        element->Variable.mut = 0;
        element->Variable.name = strdup(source->name);
        create_unknown_variable_data_type(source->data_type, &element->Variable.data_type);
        hashtable_insert(&self->hash_table, element);
    }

    hashtable_insert(&self->hash_table, function_signature_data);

    //  Function or main function are valid so enter function body
    //  Go over funciton body and analyze each tag
    if (analyze_ast(self, &function.Function.body) != 0) {
        return 1; // body returned an error
    }
    return 0; // no errors in the body and in the function itself
}

// TODO after Dominik handles it's dynamics
int function_call(AstPart call) {
    /*// itterate over arguments of the funciton, look up their data type and comapre it to
    their data
    // type
    for (int i = 0; i < function.Function.signature.args->length; i++) {
        function_sig = hashtable.get(function_call.name);
        if function_sig.args.length != function_call.args.length { return 1}
        for arg in function_call.args {
                if function_sig
                    [arg] != fn_call[arg].type{return 1}
            }
            }*/
    return 0;
}
// function is type element in HT so it can be returned to Statement_handling for data compare
HashtableEntry *variable_handling(Parser *self, AstPart statement) {
    // left side of the statement is always VariableDefinition, Identifier or ..
    //  I create instance of element in HT to use it for searching for or inserting information
    //  to the HT
    // if statement is just " 5 " then the left side is NULL, check it upfront
    if (statement.Statement.left_side == NULL) {
        return NULL;
    }
    HashtableEntry *element_variable = malloc(sizeof(HashtableEntry));
    if (element_variable == NULL) {
        fprintf(stderr, "Error allocting new_element_variable\n");
        free_hashtable_entry(element_variable);
        return NULL; // malloc error
    }
    StatementLeftSide left_side = *statement.Statement.left_side;
    //  checking left side VariableDefinition
    if (left_side.tag == StatementLeftSide_VariableDefinition) {
        // filling up the element for following operations
        //  I have to use helper function to convert data types
        create_unknown_variable_data_type(
            statement.Statement.left_side->VariableDefinition.data_type,
            &element_variable->Variable.data_type);
        element_variable->Variable.mut =
            statement.Statement.left_side->VariableDefinition.mutability;
        element_variable->Variable.name = statement.Statement.left_side->VariableDefinition.name;
        // ALSO INDENT IF IT WILL BE ADDED TODO
        // new_element_variale->Variable.indent =
        // statement.Statement.left_side->VariableDefinition.indent;

        // if I find the variable in hash table, HashTableEntry returns pointer to the element which
        // is struct
        HashtableEntry *lookup_element = hashtable_get(
            &self->hash_table, statement.Statement.left_side->VariableDefinition.name, NULL);
        // variable was not found in hash table, so I insert my element_variable
        if (lookup_element == NULL) {
            // insert new variable to the HT
            hashtable_insert(&self->hash_table, element_variable);
            // this should return pointer to the element in hash table that was just inserted and
            // represents correctly handled VariableDefinition
            return element_variable;
        }
        // If the variable is in hash table chceck if it is in the same scope (indend must match)
        /*  else {
             // if the indend of the variable is the same as in his occourance in HW, this means it
             // was already in HT and therfore that is an error
             if (statement.Statement.left_side->VariableDefinition.indent ==
                 element_variable->Variable.indent) {
                 fprintf(stdout, "Multiple declaration of the same variable\n");
                 free_hashtable_entry();
                 return NULL;
             }

             // if this variable has been found in HT but in different scope I should insert it
             hashtable_insert(&self->hash_table, element_variable);
             return element_variable;
         }*/
    }
    // checking left side Identifier
    else {
        HashtableEntry *lookup_element =
            hashtable_get(&self->hash_table, statement.Statement.left_side->Identifier.name, NULL);
        // variable was not found in hash table, so I insert my element_variable
        if (lookup_element == NULL) {
            // throw error
            fprintf(stdout, "Identifier %s is not defined in HT yet\n",
                    statement.Statement.left_side->Identifier.name);
            free_hashtable_entry(element_variable);
            return NULL;
        } else {
            // if the identifier points to the variable (var) it can be overwritten
            // if  the identifier points to the value (val) it can NOT be overwritten
            // I only return pointer to the element in HT and the caller is supposed to ask for the
            // data init and copare var and val directly
            return element_variable;
        }
    }
    return element_variable;
}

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
            // TODO fix it to ifj26.*, i leave it like this coz parser does not take it
            if (strcmp(ast->parts[i].Import.name, "ifj26.*") != 0) {
                fprintf(stderr, "Import string should be  ifj26.* \n");

                return 1; // Import string should be "ifj26.*"
            }
            break;
        case Variable:
            // if i can not find the variable in HT output 1, else output attributes
            /*if ((self->ast.parts[i].Variable.name)) {
                return 1;
                } */
            // variable:  if ("result" not in HT  and variable.definition = 1) => HT_insert
            // "result"
            //            if("result" in HT and variable.definition = 1 ) => forbidden shadowing
            //            error redefinition
            //           if("result" in HT and variable.definition = 0 )
            //  statement : if()
            /// if (right side variable.data_type == left side variable.data_type  ) proceed --
            // if (if left side == NONe - i am last statement of this function, return me
            // somehow) function : for i in body - if body.element[n-1] == im_last then check
            // return types
            //          elsif(body.element[n-1] != im_last) error

            break;
        case While:
            break;
        case Statement:
            break;
        case Arithmetic:
            break;
        case If:
            break;
        }
    }
    return 0; // if it all works out
}
