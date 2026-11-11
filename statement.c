// strdup for clang requirement
#define _POSIX_C_SOURCE 200809L

#include "debug.h"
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

static int handle_arithmetic_parentheses(Parser *self, ArithmeticPart **temp) {
    // TODO: add parentheses support for (x + y) * z
    fprintf(stderr, "TODO: parentheses in arithmetic\n");
    return 1;
}

static int handle_function_call(Parser *self, char *name,
                                ArithmeticPart *arithmetic_part) {
    FunctionArguments args = {.items = NULL, .length = 0, .capacity = 0};
    while (1) {
        Token arg;
        if (next_token(self, &arg) != 0) {
            break;
        }
        if (arg.type == T_EOF || arg.type == T_RIGHT_PAREN) {
            free_token(&arg);
            break;
        }

        FunctionArgument argument;
        DataTypeWithValue known_data_type;
        if (data_type_with_value_from_token(self, &arg, &known_data_type) ==
            0) {
            argument.name = NULL;
            if (create_known_variable_value(known_data_type,
                                            &argument.data_type) != 0) {
                free_data_type_with_value(&known_data_type);
                free_token(&arg);
                free_function_arguments(&args);
                return 1;
            }
        } else {
            if (arg.type != T_IDENTIFIER) {
                free_token(&arg);
                free_function_arguments(&args);
                return 1;
            }
            DataType *identifier_data_type;
            if (read_data_type(self, &identifier_data_type) != 0) {
                free_token(&arg);
                free_function_arguments(&args);
                return 1;
            }
            argument.name = strdup(arg.value);
            argument.data_type = NULL;
            if (argument.name == NULL) {
                free(identifier_data_type);
                free_token(&arg);
                free_function_arguments(&args);
                return 1;
            }
            if (identifier_data_type != NULL) {
                int unknown_status = create_unknown_variable_value(
                    identifier_data_type, &argument.data_type);
                free(identifier_data_type);
                if (unknown_status != 0) {
                    free(argument.name);
                    free_token(&arg);
                    free_function_arguments(&args);
                    return 1;
                }
            }
        }
        free_token(&arg);

        if (function_arguments_push(&args, argument) != 0) {
            free(argument.name);
            if (argument.data_type != NULL) {
                free_variable_value(argument.data_type);
            }
            free_function_arguments(&args);
            return 1;
        }
        Token next;
        if (next_token(self, &next) != 0) {
            free_function_arguments(&args);
            return 1;
        }
        if (next.type == T_COMMA) {
            free_token(&next);
            continue;
        }
        if (next.type == T_RIGHT_PAREN) {
            free_token(&next);
            break;
        }
        free_token(&next);
        free_function_arguments(&args);
        return 1;
    }

    char *function_name = strdup(name);
    if (function_name == NULL) {
        free_function_arguments(&args);
        return 1;
    }
    arithmetic_part->tag = ArithmeticPart_FunctionCall;
    arithmetic_part->FunctionCall.name = function_name;
    arithmetic_part->FunctionCall.arguments = args;
    return 0;
}

static int parse_left_side_statement(Parser *self, int mutability, char *name,
                                     ArithmeticPart *arithmetic_part) {
    DataType *data_type;
    if (read_data_type(self, &data_type) != 0) {
        return 1;
    }

    Token equal;
    if (expect_token(self, T_EQUALS, &equal) != 0) {
        free(data_type);
        return 1;
    }
    free_token(&equal);

    HashtableEntry *entry = malloc(sizeof(HashtableEntry));
    if (entry == NULL) {
        free(data_type);
        return 1;
    }
    entry->tag = HashtableEntry_Variable;
    entry->Variable.mut = mutability;
    entry->Variable.name = strdup(name);
    if (entry->Variable.name == NULL) {
        free(entry);
        free(data_type);
        return 1;
    }
    if (create_unknown_variable_value(data_type, &entry->Variable.data_type) !=
        0) {
        free(entry->Variable.name);
        free(entry);
        free(data_type);
        return 1;
    }
    entry->Variable.indent = self->indent;
    hashtable_insert(&self->hash_table, entry);

    arithmetic_part->tag = ArithmeticPart_Identifier;
    arithmetic_part->Identifier.name = strdup(name);
    if (arithmetic_part->Identifier.name == NULL) {
        free(data_type);
        return 1;
    }
    arithmetic_part->Identifier.data_type = data_type;
    return 0;
}

static int parse_right_side_statement(Parser *self,
                                      ArithmeticPart *right_side) {
    ArithmeticPart *temp = NULL;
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
                if (temp != NULL) {
                    free_arithmetic_part(temp);
                    free(temp);
                }
                return 1;
            }
            int status = arithmetic_part_from_token(self, &next, new_temp);
            free_token(&next);
            if (status != 0) {
                free(new_temp);
                if (temp != NULL) {
                    free_arithmetic_part(temp);
                    free(temp);
                }
                return 1;
            }
            if (temp != NULL) {
                free_arithmetic_part(temp);
                free(temp);
            }
            temp = new_temp;
            break;
        }
        case T_KEY_WORD:
            if (next.keyword == KW_return) {
                fprintf(stderr, "TODO: return\n");
            }
            free_token(&next);
            if (temp != NULL) {
                free_arithmetic_part(temp);
                free(temp);
            }
            return 1;
        case T_LEFT_PAREN:
            free_token(&next);
            if (temp != NULL && temp->tag == ArithmeticPart_Identifier) {
                ArithmeticPart function_call;
                if (handle_function_call(self, temp->Identifier.name,
                                         &function_call) != 0) {
                    free_arithmetic_part(temp);
                    free(temp);
                    return 1;
                }
                free_arithmetic_part(temp);
                *temp = function_call;
            } else {
                if (handle_arithmetic_parentheses(self, &temp) != 0) {
                    if (temp != NULL) {
                        free_arithmetic_part(temp);
                        free(temp);
                    }
                    return 1;
                }
            }
            break;
        case T_EQUALS:
        case T_GREATER:
        case T_GREATER_EQUAL:
        case T_LESS:
        case T_LESS_EQUAL:
            fprintf(stderr, "TODO: comparisons\n");
            free_token(&next);
            if (temp != NULL) {
                free_arithmetic_part(temp);
                free(temp);
            }
            return 1;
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
            if (temp != NULL) {
                free_arithmetic_part(temp);
                free(temp);
            }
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

// TODO: actually implement this
// NOTE: can we just return an `AstPart`? Because Int(i32) is already in AstPart
// so the ArithmeticPart can just become yet another variant of the `ArtPart`
// enum
int parse_statement(Parser *self, char *name, int *variable_mutability,
                    AstPart *ast_part) {
    DataType *data_type = NULL;
    if (variable_mutability != NULL) {
        ArithmeticPart left_side;
        if (parse_left_side_statement(self, *variable_mutability, name,
                                      &left_side) != 0) {
            return 1;
        }
        free(left_side.Identifier.name);
        data_type = left_side.Identifier.data_type;
    } else {
        Token token;
        if (next_token(self, &token) != 0) {
            return 1;
        }
        switch (token.type) {
        case T_EQUALS:
            free_token(&token);
            break;
        case T_LEFT_PAREN: {
            free_token(&token);
            ArithmeticPart function_call;
            if (handle_function_call(self, name, &function_call) != 0) {
                return 1;
            }
            ast_part->tag = Statement;
            ast_part->Statement.left_side = NULL;
            ast_part->Statement.right_side = function_call;
            return 0;
        }
        case T_LF: {
            free_token(&token);
            char *identifier_name = strdup(name);
            if (identifier_name == NULL) {
                return 1;
            }
            ast_part->tag = Statement;
            ast_part->Statement.left_side = NULL;
            ast_part->Statement.right_side.tag = ArithmeticPart_Identifier;
            ast_part->Statement.right_side.Identifier.name = identifier_name;
            ast_part->Statement.right_side.Identifier.data_type = NULL;
            return 0;
        }
        case T_EOF:
            fprintf(stderr, "TODO: EOF after an identifier\n");
            free_token(&token);
            return 1;
        default:
            free_token(&token);
            return 1;
        }
    }

    long hashed_index;
    HashtableEntry *found =
        hashtable_get(&self->hash_table, name, &hashed_index);
    if (found == NULL) {
        free(data_type);
        return 1;
    }
    if (found->tag != HashtableEntry_Variable) {
        fprintf(stderr, "expected a variable\n");
        free(data_type);
        return 1;
    }
    int mutable_entry = found->Variable.mut;

    HashtableEntry *left_side = malloc(sizeof(HashtableEntry));
    if (left_side == NULL) {
        free(data_type);
        return 1;
    }
    left_side->tag = HashtableEntry_Variable;
    left_side->Variable.mut = mutable_entry;
    left_side->Variable.name = strdup(name);
    if (left_side->Variable.name == NULL) {
        free(left_side);
        free(data_type);
        return 1;
    }
    int unknown_status = create_unknown_variable_value(
        data_type, &left_side->Variable.data_type);
    free(data_type);
    if (unknown_status != 0) {
        free(left_side->Variable.name);
        free(left_side);
        return 1;
    }
    left_side->Variable.indent = self->indent;
    ArithmeticPart right_side;
    if (parse_right_side_statement(self, &right_side) != 0) {
        free_hashtable_entry(left_side);
        return 1;
    }

    ast_part->tag = Statement;
    ast_part->Statement.left_side = left_side;
    ast_part->Statement.right_side = right_side;
    return 0;
}
