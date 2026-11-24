//! Disclosure
//!
//! This file was generated using an LLM - this comment is not, but the content
//! of this file is. It is only used for debugging purposes

#include "debug.h"
#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void pad(FILE *out, int level) {
    for (int i = 0; i < level * 4; i++) {
        fputc(' ', out);
    }
}

void debug_int(FILE *out, int value, int indent) {
    (void)indent;
    fprintf(out, "%d", value);
}

void debug_str(FILE *out, const char *value, int indent) {
    (void)indent;
    fputc('"', out);
    for (const unsigned char *p = (const unsigned char *)value; *p != '\0';
         p++) {
        switch (*p) {
        case '"':
            fputs("\\\"", out);
            break;
        case '\\':
            fputs("\\\\", out);
            break;
        case '\n':
            fputs("\\n", out);
            break;
        case '\r':
            fputs("\\r", out);
            break;
        case '\t':
            fputs("\\t", out);
            break;
        default:
            if (*p < 0x20 || *p == 0x7f) {
                fprintf(out, "\\u{%x}", *p);
            } else {
                fputc(*p, out);
            }
        }
    }
    fputc('"', out);
}

static void debug_f32(FILE *out, float value) {
    char text[64];
    for (int precision = 1; precision <= 9; precision++) {
        snprintf(text, sizeof(text), "%.*g", precision, (double)value);
        if (strtof(text, NULL) == value) {
            break;
        }
    }
    char *exponent = strchr(text, 'e');
    if (exponent != NULL) {
        /* Rust prints 1e16 and 1e-5, not 1e+16 and 1e-05 */
        char mantissa[64];
        size_t length = (size_t)(exponent - text);
        memcpy(mantissa, text, length);
        mantissa[length] = '\0';
        int power = atoi(exponent + 1);
        fprintf(out, "%se%d", mantissa, power);
        return;
    }
    fputs(text, out);
    if (strchr(text, '.') == NULL && strchr(text, 'n') == NULL &&
        strchr(text, 'i') == NULL) {
        fputs(".0", out);
    }
}

static void debug_single(FILE *out, const char *variant, int indent,
                         void (*inner)(FILE *, const void *, int),
                         const void *value) {
    fprintf(out, "%s(\n", variant);
    pad(out, indent + 1);
    inner(out, value, indent + 1);
    fputs(",\n", out);
    pad(out, indent);
    fputc(')', out);
}

static void inner_int(FILE *out, const void *value, int indent) {
    debug_int(out, *(const int *)value, indent);
}

static void inner_str(FILE *out, const void *value, int indent) {
    debug_str(out, (const char *)value, indent);
}

static void inner_bool(FILE *out, const void *value, int indent) {
    (void)indent;
    fputs(*(const int *)value ? "true" : "false", out);
}

static void inner_f32(FILE *out, const void *value, int indent) {
    (void)indent;
    debug_f32(out, *(const float *)value);
}

static void inner_data_type(FILE *out, const void *value, int indent) {
    debug_data_type(out, (const DataType *)value, indent);
}

static void inner_data_type_with_value(FILE *out, const void *value,
                                       int indent) {
    debug_data_type_with_value(out, (const DataTypeWithValue *)value, indent);
}

static void debug_option_data_type(FILE *out, const DataType *value,
                                   int indent) {
    if (value == NULL) {
        fputs("None", out);
        return;
    }
    debug_single(out, "Some", indent, inner_data_type, value);
}

void debug_data_type(FILE *out, const DataType *value, int indent) {
    (void)indent;
    switch (*value) {
    case DataType_Any:
        fputs("Any", out);
        break;
    case DataType_Int:
        fputs("Int", out);
        break;
    case DataType_String:
        fputs("String", out);
        break;
    case DataType_Double:
        fputs("Double", out);
        break;
    case DataType_Boolean:
        fputs("Boolean", out);
        break;
    case DataType_Unit:
        fputs("Unit", out);
        break;
    }
}

void debug_data_type_with_value(FILE *out, const DataTypeWithValue *value,
                                int indent) {
    switch (value->tag) {
    case DataTypeWithValue_Int: {
        int number = value->Int.value;
        debug_single(out, "Int", indent, inner_int, &number);
        break;
    }
    case DataTypeWithValue_String:
        debug_single(out, "String", indent, inner_str, value->String.value);
        break;
    case DataTypeWithValue_Double: {
        float number = value->Double.value;
        debug_single(out, "Double", indent, inner_f32, &number);
        break;
    }
    case DataTypeWithValue_Boolean: {
        int boolean = value->Boolean.value;
        debug_single(out, "Boolean", indent, inner_bool, &boolean);
        break;
    }
    case DataTypeWithValue_Unit:
        fputs("Unit", out);
        break;
    }
}

void debug_variable_data_type(FILE *out, const VariableDataType *value,
                              int indent) {
    if (value == NULL) {
        fputs("None", out);
        return;
    }
    if (value->tag == Known) {
        debug_single(out, "Known", indent, inner_data_type_with_value,
                     &value->Known);
    } else {
        debug_single(out, "Unknown", indent, inner_data_type, &value->Unknown);
    }
}

void debug_token(FILE *out, const Token *value, int indent) {
    if (value == NULL) {
        fputs("None", out);
        return;
    }
    switch (value->type) {
    case T_KEY_WORD:
        switch (value->keyword) {
        case KW_Boolean:
            fputs("BooleanKeyword", out);
            break;
        case KW_def:
            fputs("Def", out);
            break;
        case KW_do:
            fputs("Do", out);
            break;
        case KW_Double:
            fputs("DoubleKeyword", out);
            break;
        case KW_else:
            fputs("Else", out);
            break;
        case KW_if:
            fputs("If", out);
            break;
        case KW_import:
            fputs("Import", out);
            break;
        case KW_Int:
            fputs("IntKeyword", out);
            break;
        case KW_return:
            fputs("Return", out);
            break;
        case KW_String:
            fputs("StringKeyword", out);
            break;
        case KW_then:
            fputs("Then", out);
            break;
        case KW_Unit:
            fputs("UnitKeyword", out);
            break;
        case KW_val:
            fputs("Val", out);
            break;
        case KW_var:
            fputs("Var", out);
            break;
        case KW_while:
            fputs("While", out);
            break;
        default:
            fprintf(out, "<keyword %d>", (int)value->keyword);
        }
        break;
    case T_IDENTIFIER:
        fputs("Identifier {\n", out);
        pad(out, indent + 1);
        fputs("name: ", out);
        debug_str(out, value->value, indent + 1);
        fputs(",\n", out);
        pad(out, indent + 1);
        fputs("data_type: None,\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    case T_INTEGER: {
        int number = (int)strtol(value->value, NULL, 10);
        debug_single(out, "Int", indent, inner_int, &number);
        break;
    }
    case T_DOUBLE: {
        float number = strtof(value->value, NULL);
        debug_single(out, "Double", indent, inner_f32, &number);
        break;
    }
    case T_STRING:
        debug_single(out, "String", indent, inner_str, value->value);
        break;
    case T_LEFT_PAREN:
        fputs("OpenParen", out);
        break;
    case T_RIGHT_PAREN:
        fputs("CloseParen", out);
        break;
    case T_DOT:
        fputs("Dot", out);
        break;
    case T_MULTIPLY:
        fputs("Asterisk", out);
        break;
    case T_DIVIDED:
        fputs("Slash", out);
        break;
    case T_COLON:
        fputs("Colon", out);
        break;
    case T_SEMICOLON:
        fputs("Semicolon", out);
        break;
    case T_COMMA:
        fputs("Comma", out);
        break;
    case T_MINUS:
        fputs("Minus", out);
        break;
    case T_PLUS:
        fputs("Plus", out);
        break;
    case T_EQUALS:
        fputs("Assignment", out);
        break;
    case T_IS_EQUAL:
        fputs("Equal", out);
        break;
    case T_IS_NOT_EQUAL:
        fputs("NotEqual", out);
        break;
    case T_GREATER:
        fputs("Greater", out);
        break;
    case T_GREATER_EQUAL:
        fputs("GreaterEqual", out);
        break;
    case T_LESS:
        fputs("Less", out);
        break;
    case T_LESS_EQUAL:
        fputs("LessEqual", out);
        break;
    case T_AT:
        fputs("Main", out);
        break;
    case T_LF:
        fputs("T_LF", out);
        break;
    case T_INDENT:
        fputs("T_INDENT", out);
        break;
    case T_DEDENT:
        fputs("T_DEDENT", out);
        break;
    case T_EOF:
        fputs("T_EOF", out);
        break;
    default:
        fprintf(out, "<token %d>", (int)value->type);
    }
}

static void inner_variable_data_type(FILE *out, const void *value, int indent) {
    debug_variable_data_type(out, (const VariableDataType *)value, indent);
}

static void debug_option_variable_data_type(FILE *out,
                                            const VariableDataType *value,
                                            int indent) {
    if (value == NULL) {
        fputs("None", out);
        return;
    }
    debug_single(out, "Some", indent, inner_variable_data_type, value);
}

static void debug_option_string(FILE *out, const char *value, int indent) {
    if (value == NULL) {
        fputs("None", out);
        return;
    }
    debug_single(out, "Some", indent, inner_str, value);
}

static void inner_arithmetic_part(FILE *out, const void *value, int indent);

void debug_function_signature_argument(FILE *out,
                                       const FunctionSignatureArgument *value,
                                       int indent) {
    fputs("FunctionSignatureArgument {\n", out);
    pad(out, indent + 1);
    fputs("name: ", out);
    debug_option_string(out, value->name, indent + 1);
    fputs(",\n", out);
    pad(out, indent + 1);
    fputs("data_type: ", out);
    debug_option_data_type(out, value->data_type, indent + 1);
    fputs(",\n", out);
    pad(out, indent);
    fputc('}', out);
}

void debug_function_call_argument(FILE *out, const FunctionCallArgument *value,
                                  int indent) {
    fputs("FunctionCallArgument {\n", out);
    pad(out, indent + 1);
    fputs("name: ", out);
    debug_option_string(out, value->name, indent + 1);
    fputs(",\n", out);
    pad(out, indent + 1);
    fputs("data_type: ", out);
    if (value->data_type == NULL) {
        fputs("None", out);
    } else {
        debug_single(out, "Some", indent + 1, inner_arithmetic_part,
                     value->data_type);
    }
    fputs(",\n", out);
    pad(out, indent);
    fputc('}', out);
}

static void debug_function_signature_arguments(
    FILE *out, const FunctionSignatureArguments *value, int indent) {
    if (value->length == 0) {
        fputs("[]", out);
        return;
    }
    fputs("[\n", out);
    for (int i = 0; i < value->length; i++) {
        pad(out, indent + 1);
        debug_function_signature_argument(out, &value->items[i], indent + 1);
        fputs(",\n", out);
    }
    pad(out, indent);
    fputc(']', out);
}

static void debug_function_call_arguments(FILE *out,
                                          const FunctionCallArguments *value,
                                          int indent) {
    if (value->length == 0) {
        fputs("[]", out);
        return;
    }
    fputs("[\n", out);
    for (int i = 0; i < value->length; i++) {
        pad(out, indent + 1);
        debug_function_call_argument(out, &value->items[i], indent + 1);
        fputs(",\n", out);
    }
    pad(out, indent);
    fputc(']', out);
}

void debug_function_signature(FILE *out, const FunctionSignature *value,
                              int indent) {
    fputs("FunctionSignature {\n", out);
    pad(out, indent + 1);
    fprintf(out, "is_main: %s,\n", value->is_main ? "true" : "false");
    pad(out, indent + 1);
    fputs("name: ", out);
    debug_str(out, value->name, indent + 1);
    fputs(",\n", out);
    pad(out, indent + 1);
    fputs("args: ", out);
    debug_function_signature_arguments(out, &value->args, indent + 1);
    fputs(",\n", out);
    pad(out, indent + 1);
    fputs("return_type: ", out);
    debug_data_type(out, &value->return_type, indent + 1);
    fputs(",\n", out);
    pad(out, indent);
    fputc('}', out);
}

static void inner_arithmetic_part(FILE *out, const void *value, int indent) {
    debug_arithmetic_part(out, (const ArithmeticPart *)value, indent);
}

void debug_operation(FILE *out, const Operation *value, int indent) {
    (void)indent;
    switch (*value) {
    case Operation_Addition:
        fputs("Addition", out);
        break;
    case Operation_Subtraction:
        fputs("Subtraction", out);
        break;
    case Operation_Multiplication:
        fputs("Multiplication", out);
        break;
    case Operation_Division:
        fputs("Division", out);
        break;
    case Operation_Less:
        fputs("Less", out);
        break;
    case Operation_LessEqual:
        fputs("LessEqual", out);
        break;
    case Operation_Greater:
        fputs("Greater", out);
        break;
    case Operation_GreaterEqual:
        fputs("GreaterEqual", out);
        break;
    case Operation_NotEqual:
        fputs("NotEqual", out);
        break;
    case Operation_Equal:
        fputs("Equal", out);
        break;
    case Operation_Or:
        fputs("Or", out);
        break;
    case Operation_And:
        fputs("And", out);
        break;
    }
}

void debug_symbol(FILE *out, const Symbol *value, int indent) {
    switch (value->tag) {
    case Symbol_Variable:
        fputs("Variable {\n", out);
        pad(out, indent + 1);
        fprintf(out, "mut: %s,\n", value->Variable.mut ? "true" : "false");
        pad(out, indent + 1);
        fputs("name: ", out);
        debug_str(out, value->Variable.name, indent + 1);
        fputs(",\n", out);
        pad(out, indent + 1);
        fputs("data_type: ", out);
        debug_option_variable_data_type(out, value->Variable.data_type,
                                        indent + 1);
        fputs(",\n", out);
        pad(out, indent + 1);
        fprintf(out, "indent: %d,\n", (int)value->Variable.indent);
        pad(out, indent);
        fputc('}', out);
        break;
    case Symbol_FunctionSignature:
        fputs("FunctionSignature {\n", out);
        pad(out, indent + 1);
        fprintf(out, "is_main: %s,\n",
                value->FunctionSignature.is_main ? "true" : "false");
        pad(out, indent + 1);
        fputs("name: ", out);
        debug_str(out, value->FunctionSignature.name, indent + 1);
        fputs(",\n", out);
        pad(out, indent + 1);
        fputs("args: ", out);
        debug_function_signature_arguments(out, &value->FunctionSignature.args,
                                           indent + 1);
        fputs(",\n", out);
        pad(out, indent + 1);
        fputs("return_type: ", out);
        debug_data_type(out, &value->FunctionSignature.return_type, indent + 1);
        fputs(",\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    case Symbol_FunctionCall:
        fputs("FunctionCall {\n", out);
        pad(out, indent + 1);
        fputs("name: ", out);
        debug_str(out, value->FunctionCall.name, indent + 1);
        fputs(",\n", out);
        pad(out, indent + 1);
        fputs("arguments: ", out);
        debug_function_call_arguments(out, &value->FunctionCall.arguments,
                                      indent + 1);
        fputs(",\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    }
}

void debug_hashtable(FILE *out, const HashTable *value, int indent) {
    fputs("HashTable {\n", out);
    for (long i = 0; i < HASH_TABLE_SIZE; i++) {
        if (value->items[i] == NULL) {
            continue;
        }
        pad(out, indent + 1);
        fprintf(out, "%ld: ", i);
        debug_symbol(out, (const Symbol *)value->items[i]->symbol_data_type,
                     indent + 1);
        fputs(",\n", out);
    }
    pad(out, indent);
    fputc('}', out);
}

void debug_statement_left_side(FILE *out, const StatementLeftSide *value,
                               int indent) {
    switch (value->tag) {
    case StatementLeftSide_VariableDefinition:
        fputs("VariableDefinition {\n", out);
        pad(out, indent + 1);
        fputs("name: ", out);
        debug_str(out, value->VariableDefinition.name, indent + 1);
        fputs(",\n", out);
        pad(out, indent + 1);
        fputs("data_type: ", out);
        debug_option_data_type(out, value->VariableDefinition.data_type,
                               indent + 1);
        fputs(",\n", out);
        pad(out, indent + 1);
        fprintf(out, "mutability: %s,\n",
                value->VariableDefinition.mutability ? "true" : "false");
        pad(out, indent);
        fputc('}', out);
        break;
    case StatementLeftSide_Identifier:
        fputs("Identifier {\n", out);
        pad(out, indent + 1);
        fputs("name: ", out);
        debug_str(out, value->Identifier.name, indent + 1);
        fputs(",\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    }
}

void debug_arithmetic_part(FILE *out, const ArithmeticPart *value, int indent) {
    switch (value->tag) {
    case ArithmeticPart_Operation:
        fputs("Operation {\n", out);
        pad(out, indent + 1);
        fputs("operation: ", out);
        debug_operation(out, &value->Operation.operation, indent + 1);
        fputs(",\n", out);
        pad(out, indent + 1);
        fputs("left_side: ", out);
        debug_arithmetic_part(out, value->Operation.left_side, indent + 1);
        fputs(",\n", out);
        pad(out, indent + 1);
        fputs("right_side: ", out);
        debug_arithmetic_part(out, value->Operation.right_side, indent + 1);
        fputs(",\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    case ArithmeticPart_Int: {
        int number = value->Int.value;
        debug_single(out, "Int", indent, inner_int, &number);
        break;
    }
    case ArithmeticPart_Double: {
        float number = value->Double.value;
        debug_single(out, "Double", indent, inner_f32, &number);
        break;
    }
    case ArithmeticPart_String:
        debug_single(out, "String", indent, inner_str, value->String.value);
        break;
    case ArithmeticPart_Boolean: {
        int boolean = value->Boolean.value;
        debug_single(out, "Boolean", indent, inner_bool, &boolean);
        break;
    }
    case ArithmeticPart_Identifier:
        fputs("Identifier {\n", out);
        pad(out, indent + 1);
        fputs("name: ", out);
        debug_str(out, value->Identifier.name, indent + 1);
        fputs(",\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    case ArithmeticPart_FunctionCall:
        fputs("FunctionCall {\n", out);
        pad(out, indent + 1);
        fputs("name: ", out);
        debug_str(out, value->FunctionCall.name, indent + 1);
        fputs(",\n", out);
        pad(out, indent + 1);
        fputs("arguments: ", out);
        debug_function_call_arguments(out, &value->FunctionCall.arguments,
                                      indent + 1);
        fputs(",\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    case ArithmeticPart_Unit:
        fputs("Unit", out);
        break;
    case ArithmeticPart_Not:
        fputs("Not {\n", out);
        pad(out, indent + 1);
        fputs("operand: ", out);
        debug_arithmetic_part(out, value->Not.operand, indent + 1);
        fputs(",\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    }
}

void debug_ast_parts(FILE *out, const Ast *value, int indent) {
    if (value->length == 0) {
        fputs("[]", out);
        return;
    }
    fputs("[\n", out);
    for (int i = 0; i < value->length; i++) {
        pad(out, indent + 1);
        debug_ast_part(out, &value->parts[i], indent + 1);
        fputs(",\n", out);
    }
    pad(out, indent);
    fputc(']', out);
}

static void debug_else(FILE *out, const Else *value, int indent);

static void debug_if(FILE *out, const IfStatement *value, int indent) {
    fputs("If {\n", out);
    pad(out, indent + 1);
    fputs("condition: ", out);
    debug_ast_part(out, value->condition, indent + 1);
    fputs(",\n", out);
    pad(out, indent + 1);
    fputs("body: ", out);
    debug_ast_parts(out, &value->body, indent + 1);
    fputs(",\n", out);
    pad(out, indent + 1);
    fputs("else: ", out);
    if (value->else_statement == NULL) {
        fputs("None", out);
    } else {
        fputs("Some(\n", out);
        pad(out, indent + 2);
        debug_else(out, value->else_statement, indent + 2);
        fputs(",\n", out);
        pad(out, indent + 1);
        fputc(')', out);
    }
    fputs(",\n", out);
    pad(out, indent);
    fputc('}', out);
}

static void inner_if(FILE *out, const void *value, int indent) {
    debug_if(out, (const IfStatement *)value, indent);
}

static void debug_else(FILE *out, const Else *value, int indent) {
    switch (value->tag) {
    case Else_Else_Statement:
        fputs("Else {\n", out);
        pad(out, indent + 1);
        fputs("body: ", out);
        debug_ast_parts(out, &value->Else_Statement.body, indent + 1);
        fputs(",\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    case Else_ElseIf:
        debug_single(out, "ElseIf", indent, inner_if, value->ElseIf);
        break;
    }
}

void debug_ast_part(FILE *out, const AstPart *value, int indent) {
    switch (value->tag) {
    case Function:
        fputs("Function {\n", out);
        pad(out, indent + 1);
        fputs("signature: ", out);
        debug_function_signature(out, &value->Function.signature, indent + 1);
        fputs(",\n", out);
        pad(out, indent + 1);
        fputs("body: ", out);
        debug_ast_parts(out, &value->Function.body, indent + 1);
        fputs(",\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    case Import:
        fputs("Import {\n", out);
        pad(out, indent + 1);
        fputs("name: ", out);
        debug_str(out, value->Import.name, indent + 1);
        fputs(",\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    case If:
        debug_single(out, "If", indent, inner_if, &value->If);
        break;
    case While:
        fputs("While {\n", out);
        pad(out, indent + 1);
        fputs("condition: ", out);
        debug_ast_part(out, value->While.condition, indent + 1);
        fputs(",\n", out);
        pad(out, indent + 1);
        fputs("body: ", out);
        debug_ast_parts(out, &value->While.body, indent + 1);
        fputs(",\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    case Statement:
        fputs("Statement {\n", out);
        pad(out, indent + 1);
        fputs("left_side: ", out);
        if (value->Statement.left_side == NULL) {
            fputs("None", out);
        } else {
            fputs("Some(\n", out);
            pad(out, indent + 2);
            debug_statement_left_side(out, value->Statement.left_side,
                                      indent + 2);
            fputs(",\n", out);
            pad(out, indent + 1);
            fputc(')', out);
        }
        fputs(",\n", out);
        pad(out, indent + 1);
        fputs("right_side: ", out);
        debug_arithmetic_part(out, &value->Statement.right_side, indent + 1);
        fputs(",\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    case Arithmetic:
        debug_single(out, "Arithmetic", indent, inner_arithmetic_part,
                     &value->Arithmetic);
        break;
    case Return:
        fputs("Return {\n", out);
        pad(out, indent + 1);
        fputs("expression: ", out);
        debug_arithmetic_part(out, &value->Return.expression, indent + 1);
        fputs(",\n", out);
        pad(out, indent);
        fputc('}', out);
        break;
    }
}

void debug_ast(FILE *out, const Ast *value, int indent) {
    fputs("Ast {\n", out);
    pad(out, indent + 1);
    fputs("ast_parts: ", out);
    debug_ast_parts(out, value, indent + 1);
    fputs(",\n", out);
    pad(out, indent);
    fputc('}', out);
}
