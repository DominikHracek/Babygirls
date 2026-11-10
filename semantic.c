#include "semantic.h"
#include "parser.c"
#include "parser.h"
#include "scanner.c"

int function_call(AstPart call) {
    /*// itterate over arguments of the funciton, look up their data type and comapre it to their
    data
    // type
    for (int i = 0; i < function.Function.signature.args->length; i++) {
        function_sig = hashtable.get(function_call.name);
        if function_sig.args.length != function_call.args.length { return 1}
        for arg in function_call.args {
                if function_sig
                    [arg] != fn_call[arg].type{return 1}
            }
            }*/
    return 1;
}

// from parser call a function for counting @main and evaluate it
int semantic_parse(Parser *self) {
    if (self->main_found != 1) {
        return 1; // error - there should be only one main
    }
    return 0;
}

static int function_handling(Parser *self, AstPart function) {
    // TODO handle signature and body, when in body -> call unknown_tag

    // go over signature and check if it's main
    // Function is main and is invalid
    if (function.Function.signature.is_main == 1 &&
        (function.Function.signature.args->length != 0 ||
         *function.Function.signature.return_type != DataType_Unit)) {
        return 1; // error - main does have parameters or does not return Unit
    }

    // Function is main and it's valid so parse

    // go over funciton body and analyze each tag
    for (int i = 0; i < function.Function.body.length; i++) {
        int result = unknown_tag(self);
        // there was an error
        if (result != 0) {
            return result;
        }
    }

    return 0; // so far no error messages just "0 if success" "1 if failiure"
}

// function which geos over vector of parsed elements and determines their tag
int unknown_tag(Parser *self) {

    for (int i = 0; i < self->ast.length; i++) {
        switch (self->ast.parts[i].tag) {
        case Function:
            // if the function returns non-zero value the condition will pass and it will return
            // 0
            if (function_handling(self, self->ast.parts[i])) {
                return 1; // error
            }

            break;
        case Import:
            break;
        case Variable:
            break;
        case Greater:
            break;
        case Int:
            break;
        case Double:
            break;
        case String:
            break;
        case While:
            break;
        case Less:
            break;
        case GreaterEqual:
            break;
        case LessEqual:
            break;
        case Unit:
            break;
        case Statement:
            break;
        case Arithmetic:
            break;
        }
    }
    return 0; // if it all works out
}
