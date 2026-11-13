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
    if (function.Function.signature.is_main == 1 &&
        (function.Function.signature.args.length != 0 ||
         function.Function.signature.return_type != DataType_Unit)) {
        fprintf(stderr, "error - main does have parameters or does not return Unit\n");

        return 1; // error - main does have parameters or does not return Unit
    }

    // when function is defined with parameters, i have to make sure that when it is called in the
    // program (hence the name function call) i can compare types of those paramters, their count,
    // the actuall name that they belong to and the return type of the function. I want to be able
    // to check these data when someone calls this function.
    HashtableEntry *function_signature_data =
        malloc(function.Function.signature.args.length * sizeof(HashtableEntry));
    if (function_signature_data == NULL) {
        fprintf(stderr, "Error allocting vector function_signature_data\n");
        return 1; // malloc error

        function_signature_data->FunctionSignature.arguments.length =
            function.Function.signature.args.length;

        function_signature_data->FunctionSignature.name = function.Function.signature.name;

        function_signature_data->FunctionSignature.return_type =
            function.Function.signature.return_type;

        // The tag let's me know what type of element is it
        function_signature_data->tag = HashtableEntry_FunctionSignature;

        // for every parameter of the function i create a element and store its attributes
        DataType *args_data_types_array =
            malloc(function.Function.signature.args.length * sizeof(DataType));
        if (args_data_types_array == NULL) {
            fprintf(stderr, "Error allocting vector args_data_types_array\n");
            return 1; // malloc error
        }

        for (int i = 0; i < function.Function.signature.args.length; i++) {
            HashtableEntry *element = malloc(sizeof(HashtableEntry));
            if (element == NULL) {
                fprintf(stderr, "Error allocting vector elemenet\n");
                return 1; // malloc error
            }
            element->Variable.mut = 0;
            element->Variable.data_type =
                function.Function.signature.args.items[i].data_type->VariableValue,
            element->Variable.name = function.Function.signature.args.items[i].name;

            element->tag = HashtableEntry_Variable;
            hashtable_insert(&self->hash_table, element);

            // this stores it into HT as variable spefically
            // Pushing all of the argument elements (structs) into this vector
            args_data_types_array[i] =
                function.Function.signature.args.items[i].data_type->VariableValue->Unknown;
        }

        // TODO after commmit from Dominik, throw there that array of argument types
        // function_signature_data->FunctionSignature.arguments.items = args_data_types_array;

        hashtable_insert(&self->hash_table, function_signature_data);

        //  Function or main function are valid so enter function body
        //  Go over funciton body and analyze each tag
        for (int i = 0; i < function.Function.body.length; i++) {

            int result = analyze_ast(self, &self->ast);
            // body returned an error
            if (result != 0) {
                return result;
            }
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

    // I output wether it was found and if so then i output the struct of attributes of that
    // specific variable
    /*int variable_handling(Parser *self, AstPart variable, HashtableEntry attributes) {
        // i find the variable based on its name, so if the name is not in HT then it's an error
        // if () {
        //    return 1; // variable was not found in the table of symbols (hash table)}
        return 0;
        }*/

    // Function which geos over vector of parsed elements and determines their tag
    int unknown_tag(Parser * self) {

        for (int i = 0; i < self->ast.length; i++) {
            switch (self->ast.parts[i].tag) {
            case Function:
                // if the function returns non-zero value the condition will pass and it will return
                // 0
                if (function_handling(self, self->ast.parts[i])) {
                    fprintf(stderr,
                            "error in the body or directly in function definition/declaration\n");

                    return 1; // error in the body or directly in function definition/declaration
                }
                break;
            case Import:
                // strcmp returns 0 if both strings are the same
                if (strcmp(self->ast.parts[i].Import.name, "ifj26.*") != 0) {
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
