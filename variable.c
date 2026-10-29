// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

#include "hashtable.h"
#include "parser.h"
#include "scanner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int handle_operation(Parser *self, ArithmeticPart **temp,
                            Operation operation) {
    ArithmeticPart *left_side = *temp;
    if (left_side == NULL) {
        return 1;
    }
    *temp = NULL;

    Token *peeked;
    if (peek_token(self, &peeked) != 0 || peeked->type == T_EOF ||
        peeked->type == T_LF) {
        free_arithmetic_part(left_side);
        free(left_side);
        return 1;
    }
    Token right_side_token;
    next_token(self, &right_side_token);

    ArithmeticPart *right_side = malloc(sizeof(ArithmeticPart));
    if (right_side == NULL) {
        free_token(&right_side_token);
        free_arithmetic_part(left_side);
        free(left_side);
        return 1;
    }
    int status =
        arithmetic_part_from_token(self, &right_side_token, right_side);
    free_token(&right_side_token);
    if (status != 0) {
        free(right_side);
        free_arithmetic_part(left_side);
        free(left_side);
        return 1;
    }

    // TODO: handle parentheses
    ArithmeticPart *result = malloc(sizeof(ArithmeticPart));
    if (result == NULL) {
        free_arithmetic_part(right_side);
        free(right_side);
        free_arithmetic_part(left_side);
        free(left_side);
        return 1;
    }
    result->tag = ArithmeticPart_Operation;
    result->Operation.operation = operation;
    result->Operation.left_side = left_side;
    result->Operation.right_side = right_side;
    *temp = result;
    return 0;
}

static int handle_parenthesis(Parser *self, ArithmeticPart **temp) {
    if (*temp != NULL && (*temp)->tag == ArithmeticPart_Identifier) {
        char *name = (*temp)->Identifier.name;
        DataType *data_type = (*temp)->Identifier.data_type;
        FunctionArguments *args = malloc(sizeof(FunctionArguments));
        if (args == NULL) {
            return 1;
        }
        args->items = NULL;
        args->length = 0;
        args->capacity = 0;
        while (1) {
            Token arg;
            if (next_token(self, &arg) != 0) {
                break;
            }
            if (arg.type == T_EOF) {
                free_token(&arg);
                break;
            }
            if (arg.type != T_IDENTIFIER && arg.type != T_STRING &&
                arg.type != T_INTEGER && arg.type != T_DOUBLE) {
                free_token(&arg);
                free_function_arguments(args);
                free(args);
                return 1;
            }
            FunctionArgument argument;
            argument.type = arg.type;
            argument.name = strdup(arg.value);
            argument.data_type = NULL;
            free_token(&arg);
            if (argument.name == NULL) {
                free_function_arguments(args);
                free(args);
                return 1;
            }
            if (argument.type == T_IDENTIFIER &&
                read_data_type(self, &argument.data_type) != 0) {
                free(argument.name);
                free_function_arguments(args);
                free(args);
                return 1;
            }
            if (function_arguments_push(args, argument) != 0) {
                free(argument.name);
                free(argument.data_type);
                free_function_arguments(args);
                free(args);
                return 1;
            }
            Token next;
            if (next_token(self, &next) != 0) {
                free_function_arguments(args);
                free(args);
                return 1;
            }
            if (next.type == T_COLON) {
                free_token(&next);
                continue;
            }
            if (next.type == T_RIGHT_PAREN) {
                free_token(&next);
                break;
            }
            free_token(&next);
            free_function_arguments(args);
            free(args);
            return 1;
        }

        long hashed_index;
        HashtableEntry *entry =
            hashtable_get(&self->hash_table, name, &hashed_index);
        if (entry == NULL) {
            free_function_arguments(args);
            free(args);
            return 1;
        }

        FunctionSignature signature;
        // This can be false as no function can call main.
        // Main would have to be recursive for this to be a problem
        signature.is_main = 0;
        signature.indent = entry->indent;
        signature.name = strdup(name);
        if (signature.name == NULL) {
            free_function_arguments(args);
            free(args);
            return 1;
        }
        signature.args = args;
        if (copy_data_type(data_type, &signature.return_type) != 0) {
            free(signature.name);
            free_function_arguments(args);
            free(args);
            return 1;
        }

        free((*temp)->Identifier.name);
        free((*temp)->Identifier.data_type);
        (*temp)->tag = ArithmeticPart_Function;
        (*temp)->Function.signature = signature;
    } else {
        fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__, __LINE__);
        abort();
    }
    // TODO: add parentheses support for (x + y) * z
    return 0;
}

// TODO: actually implement this
// NOTE: can we just return an `AstPart`? Because Int(i32) is already in AstPart
// so the ArithmeticPart can just become yet another variant of the `ArtPart`
// enum
int parse_statement(Parser *self, Token *identifier, DataType *left_data_type,
                    ArithmeticPart *right_side) {
    if (identifier->type != T_IDENTIFIER) {
        return 1;
    }

    ArithmeticPart *temp = malloc(sizeof(ArithmeticPart));
    if (temp == NULL) {
        return 1;
    }
    temp->tag = ArithmeticPart_Identifier;
    temp->Identifier.name = strdup(identifier->value);
    if (temp->Identifier.name == NULL) {
        free(temp);
        return 1;
    }
    if (copy_data_type(left_data_type, &temp->Identifier.data_type) != 0) {
        free(temp->Identifier.name);
        free(temp);
        return 1;
    }

    while (1) {
        Token *peeked;
        if (peek_token(self, &peeked) != 0 || peeked->type == T_EOF ||
            peeked->type == T_LF) {
            break;
        }
        Token next;
        next_token(self, &next);
        switch (next.type) {
        case T_DOUBLE:
        case T_IDENTIFIER:
        case T_INTEGER: {
            ArithmeticPart *new_temp = malloc(sizeof(ArithmeticPart));
            if (new_temp == NULL) {
                free_token(&next);
                free_arithmetic_part(temp);
                free(temp);
                return 1;
            }
            int status = arithmetic_part_from_token(self, &next, new_temp);
            free_token(&next);
            if (status != 0) {
                free(new_temp);
                free_arithmetic_part(temp);
                free(temp);
                return 1;
            }
            free_arithmetic_part(temp);
            free(temp);
            temp = new_temp;
            break;
        }
        case T_KEY_WORD:
            if (next.keyword == KW_return) {
                fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__,
                        __LINE__);
                abort();
            }
            free_token(&next);
            free_arithmetic_part(temp);
            free(temp);
            return 1;
        case T_LEFT_PAREN:
            free_token(&next);
            if (handle_parenthesis(self, &temp) != 0) {
                free_arithmetic_part(temp);
                free(temp);
                return 1;
            }
            break;
        case T_EQUALS:
        case T_GREATER:
        case T_GREATER_EQUAL:
        case T_LESS:
        case T_LESS_EQUAL:
            fprintf(stderr, "not yet implemented: %s:%d\n", __FILE__, __LINE__);
            abort();
        case T_MULTIPLY:
            free_token(&next);
            if (handle_operation(self, &temp, Operation_Multiplication) != 0) {
                return 1;
            }
            break;
        case T_DIVIDED:
            free_token(&next);
            if (handle_operation(self, &temp, Operation_Division) != 0) {
                return 1;
            }
            break;
        case T_MINUS:
            free_token(&next);
            if (handle_operation(self, &temp, Operation_Subtraction) != 0) {
                return 1;
            }
            break;
        case T_PLUS:
            free_token(&next);
            if (handle_operation(self, &temp, Operation_Addition) != 0) {
                return 1;
            }
            break;
        default:
            free_token(&next);
            free_arithmetic_part(temp);
            free(temp);
            return 1;
        }
    }
    if (temp == NULL) {
        return 1;
    }
    *right_side = *temp;
    free(temp);
    return 0;
}

static int parse_variable(Parser *self, int mut, AstPart *ast_part) {
    Token identifier;
    if (expect_token(self, T_IDENTIFIER, &identifier) != 0) {
        return 1;
    }
    DataType *left_data_type;
    if (read_data_type(self, &left_data_type) != 0) {
        free_token(&identifier);
        return 1;
    }

    HashtableEntry *left_size_variable = malloc(sizeof(HashtableEntry));
    if (left_size_variable == NULL) {
        free(left_data_type);
        free_token(&identifier);
        return 1;
    }
    left_size_variable->mut = 1;
    left_size_variable->name = strdup(identifier.value);
    if (left_size_variable->name == NULL) {
        free(left_size_variable);
        free(left_data_type);
        free_token(&identifier);
        return 1;
    }
    if (create_unknown_variable_value(left_data_type,
                                      &left_size_variable->data_type) != 0) {
        free(left_size_variable->name);
        free(left_size_variable);
        free(left_data_type);
        free_token(&identifier);
        return 1;
    }
    left_size_variable->indent = self->indent;

    HashtableEntry *inserted;
    if (clone_hashtable_entry(left_size_variable, &inserted) != 0) {
        free_hashtable_entry(left_size_variable);
        free(left_data_type);
        free_token(&identifier);
        return 1;
    }
    hashtable_insert(&self->hash_table, inserted);

    Token equal;
    if (expect_token(self, T_EQUALS, &equal) != 0) {
        free_hashtable_entry(left_size_variable);
        free(left_data_type);
        free_token(&identifier);
        return 1;
    }
    free_token(&equal);

    ArithmeticPart right_side;
    int status =
        parse_statement(self, &identifier, left_data_type, &right_side);
    free_token(&identifier);
    free(left_data_type);
    if (status != 0) {
        free_hashtable_entry(left_size_variable);
        return 1;
    }

    left_size_variable->mut = mut;
    char *name = strdup(left_size_variable->name);
    if (name == NULL) {
        free_arithmetic_part(&right_side);
        free_hashtable_entry(left_size_variable);
        return 1;
    }
    HashtableEntry *replacement;
    if (clone_hashtable_entry(left_size_variable, &replacement) != 0) {
        free(name);
        free_arithmetic_part(&right_side);
        free_hashtable_entry(left_size_variable);
        return 1;
    }
    hashtable_replace(&self->hash_table, name, replacement);
    free(name);

    ast_part->tag = Statement;
    ast_part->Statement.left_side = left_size_variable;
    ast_part->Statement.right_side = right_side;
    return 0;
}

int parse_immutable_variable(Parser *self, AstPart *ast_part) {
    return parse_variable(self, 0, ast_part);
}

int parse_mutable_variable(Parser *self, AstPart *ast_part) {
    return parse_variable(self, 1, ast_part);
}
