#include <CUnit/Basic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//  loading the enums
#include "scanner.c"
#include "scanner.h"

//  funkcia, ktorá simuluje stdin
static void set_input_string(const char *input) {
    FILE *stream = fmemopen((void *)input, strlen(input), "r");
    stdin = stream;
}

void token_kew_word(void) {
    // v rámci jedného unit testu otestujem každý keyword
    tKeyword expected_keywords[] = {
        KW_def, KW_do,     KW_Double,  KW_else, KW_if,    KW_import,
        KW_Int, KW_return, KW_String,  KW_then, KW_Unit,  KW_val,
        KW_var, KW_while,  KW_Boolean, KW_case, KW_class, KW_extension,
        KW_for, KW_List,   KW_match,   KW_type};
    set_input_string(
        "def do Double else if import Int return String then Unit val "
        "var while Boolean case class extension for List match type");
    Token t;
    size_t count = sizeof(expected_keywords) / sizeof(expected_keywords[0]);
    printf("\n");
    for (int i = 0; i < count; i++) {
        init_token(&t);
        int verdict = get_next_token(&t);

        // porovnám, či správne rozpoznal, že ide o typ keyword
        CU_ASSERT_EQUAL(t.type, T_KEY_WORD);
        // zistí, či sa jedná presne o ten keyword, ktorý je v enum
        CU_ASSERT_EQUAL(t.keyword, expected_keywords[i]);
    }
}

void token_type(void) {
    tType expected_token_types[] = {
        T_KEY_WORD,   T_IDENTIFIER,   T_INTEGER,    T_DOUBLE,  T_STRING,
        T_LF,         T_INDENT,       T_INTEGER,    T_LF,      T_DEDENT,
        T_LEFT_PAREN, T_RIGHT_PAREN,  T_MULTIPLY,   T_DIVIDED, T_PLUS,
        T_MINUS,      T_LESS,         T_LESS_EQUAL, T_GREATER, T_GREATER_EQUAL,
        T_IS_EQUAL,   T_IS_NOT_EQUAL, T_EQUALS,     T_COMMA,   T_SEMICOLON,
        T_COLON,      T_DOT,          T_AT,         T_LF,      T_EOF};
    size_t count =
        sizeof(expected_token_types) / sizeof(expected_token_types[0]);
    set_input_string("var variable 12 0.15 \"stringerinos\" \n    198\n( ) * / "
                     "+ - < <= > >= == != = , ; : . @ ");

    Token t;
    for (int i = 0; i < count; i++) {
        init_token(&t);
        int verdict = get_next_token(&t);
        CU_ASSERT_EQUAL(t.type, expected_token_types[i]);
        printf("line %d type %d KW %d [%s]\n", t.line, t.type, t.keyword,
               t.value);
    }
}

void test_statement(void) {
    tKeyword expected_keywords[] = {KW_var, KW_0, KW_0, KW_Int, KW_0, KW_0,
                                    KW_0,   KW_0, KW_0, KW_0,   KW_0, KW_0};
    tType types[] = {T_KEY_WORD, T_IDENTIFIER, T_COLON,      T_KEY_WORD,
                     T_EQUALS,   T_IDENTIFIER, T_LEFT_PAREN, T_RIGHT_PAREN,
                     T_PLUS,     T_INTEGER,    T_LF,         T_EOF};
    set_input_string("var variable: Int = parse() + 1\n");
    size_t count = sizeof(expected_keywords) / sizeof(expected_keywords[0]);
    Token t;
    for (int i = 0; i < count; i++) {
        init_token(&t);
        int verdict = get_next_token(&t);

        CU_ASSERT_EQUAL(verdict, 0);
        CU_ASSERT_EQUAL(t.keyword, expected_keywords[i]);
        printf("%d %d\n", t.type, types[i]);
        CU_ASSERT_EQUAL(t.type, types[i]);
    }
}

void test_error_unclosed_string(void) {
    // simuluje chybovy vstup, chybi koncova uvozovka pred koncem radku
    set_input_string("\"string not finished\n");
    Token t;
    init_token(&t);
    int verdict = get_next_token(&t);
    CU_ASSERT_NOT_EQUAL(verdict, 0);
}

void test_error_invalid_char(void) {
    // simuluje chybovy znak ktery se v jazyce nevyskytuje
    set_input_string("~\n");
    Token t;
    init_token(&t);
    int verdict = get_next_token(&t);
    CU_ASSERT_NOT_EQUAL(verdict, 0);
}

void test_error_invalid_escape_sequence(void) {
    // simuluje lexikalni chybu: neplatna escape sekvence \x v retezci
    set_input_string("\"string: \\x \"\n");
    Token t;
    init_token(&t);
    int verdict = get_next_token(&t);
    CU_ASSERT_NOT_EQUAL(verdict, 0);
}

void test_error_malformed_number(void) {
    // simuluje lexikalni chybu: nedokoncene desetinne cislo (chybi cislice za 'e')
    set_input_string("15.5e\n");
    Token t;
    init_token(&t);
    int verdict = get_next_token(&t);
    CU_ASSERT_NOT_EQUAL(verdict, 0);
}

void test_error_unclosed_block_comment(void) {
    // simuluje lexikalni chybu: neukonceny viceradkovy komentar
    set_input_string("/* this com. has no end \n var x = 5; \n");
    Token t;
    init_token(&t);
    int verdict = get_next_token(&t);
    CU_ASSERT_NOT_EQUAL(verdict, 0);
}

void test_error_missing_fraction(void) {
    // simuluje lexikalni chybu: desetinne cislo konci teckou, chybi cislice
    set_input_string("15. \n");
    Token t;
    init_token(&t);
    int verdict = get_next_token(&t);
    CU_ASSERT_NOT_EQUAL(verdict, 0);
}

void test_error_tab_indentation(void) {
    // simuluje lexikalni chybu: pouziti tabulatoru na zacatku radku misto mezer
    set_input_string("\tvar x = 5\n");
    Token t;
    init_token(&t);
    int verdict = get_next_token(&t);
    CU_ASSERT_NOT_EQUAL(verdict, 0);
}

void test_error_leading_zero(void) {
    // simuluje lexikalni chybu: nenulovy literal nesmi zacinat nulou
    set_input_string("0123 \n");
    Token t;
    init_token(&t);
    int verdict = get_next_token(&t);
    CU_ASSERT_NOT_EQUAL(verdict, 0);
}

void test_error_unclosed_nested_comment(void) {
    // simuluje lexikalni chybu: vnoreny komentar je zavreny, ale vnejsi nikoliv
    set_input_string("/* aa /* bb */ missing end of com. \n");
    Token t;
    init_token(&t);
    int verdict = get_next_token(&t);
    CU_ASSERT_NOT_EQUAL(verdict, 0);
}

void test_error_forbidden_float_suffix(void) {
    // simuluje lexikalni chybu: pouziti sufixu 'f' u deset. cisla
    set_input_string("15.5f \n");
    Token t;
    init_token(&t);
    int verdict = get_next_token(&t);
    CU_ASSERT_NOT_EQUAL(verdict, 0);
}

int main(void) {
    // 1. Inicializácia registra testov
    if (CUE_SUCCESS != CU_initialize_registry())
        return CU_get_error();

    // 2. Vytvorenie sady testov (suite)
    CU_pSuite pSuite = CU_add_suite("Lexer_Test_Suite", NULL, NULL);
    if (NULL == pSuite) {
        CU_cleanup_registry();
        return CU_get_error();
    }
    // || (NULL == CU_add_test(pSuite, "token_kew_word", token_kew_word))
    // 3. Pridanie konkrétnych testov do sady
    if ((NULL == CU_add_test(pSuite, "token_type", token_type)) ||
        (NULL == CU_add_test(pSuite, "test_statement", test_statement)) ||
        (NULL == CU_add_test(pSuite, "token_kew_word", token_kew_word)) ||
        (NULL == CU_add_test(pSuite, "test_error_unclosed_string", test_error_unclosed_string))||
        (NULL == CU_add_test(pSuite, "test_error_invalid_char", test_error_invalid_char)) ||
        (NULL == CU_add_test(pSuite, "test_error_invalid_escape_sequence", test_error_invalid_escape_sequence)) ||
        (NULL == CU_add_test(pSuite, "test_error_malformed_number", test_error_malformed_number)) ||
        (NULL == CU_add_test(pSuite, "test_error_unclosed_block_comment", test_error_unclosed_block_comment)) ||
        (NULL == CU_add_test(pSuite, "test_error_missing_fraction", test_error_missing_fraction))||
        (NULL == CU_add_test(pSuite, "test_error_tab_indentation", test_error_tab_indentation)) ||
        (NULL == CU_add_test(pSuite, "test_error_leading_zero", test_error_leading_zero))||
        (NULL == CU_add_test(pSuite, "test_error_unclosed_nested_comment", test_error_unclosed_nested_comment))||
        (NULL == CU_add_test(pSuite, "test_error_forbidden_float_suffix", test_error_forbidden_float_suffix))){
        CU_cleanup_registry();
        return CU_get_error();
    }

    // 4. Spustenie testov a výpis do konzoly
    CU_basic_set_mode(CU_BRM_VERBOSE);
    CU_basic_run_tests();

    // 5. Upratanie pamäte po testoch
    CU_cleanup_registry();
    return CU_get_error();
}
