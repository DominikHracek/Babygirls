#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <CUnit/Basic.h>

//loading the enums
#include "scanner.h"
#include "scanner.c"

//funkcia, ktorá simuluje stdin
static void set_input_string(const char *input) {
    FILE *stream = fmemopen((void*)input, strlen(input), "r");
    stdin = stream;
}

void token_kew_word(void){
    //v rámci jedného unit testu otestujem každý keyword
    tKeyword expected_keywords[] = {KW_0, KW_def,KW_do,KW_Double,KW_else,KW_if,KW_import,KW_Int,KW_return,KW_String,KW_then,KW_Unit,KW_val,KW_var,KW_while, KW_Boolean, KW_case, KW_class, KW_extension, KW_for, KW_List, KW_match,KW_type};
    set_input_string("variable def do Double else if import Int return String then Unit val var while Boolean case class extension for List match type");
    Token t;
    size_t count = sizeof(expected_keywords) / sizeof(expected_keywords[0]);
    printf("\n");
    for(int i = 0; i < count; i++){
        init_token(&t);
        int verdict = get_next_token(&t);

        // najprv zistím, či sa podarilo zanalizovať Key Word zo stringu (stdin)
        CU_ASSERT_EQUAL(verdict, 0);
        // porovnám, či správne rozpoznal, že ide o typ keyword
        CU_ASSERT_EQUAL(t.type, T_KEY_WORD);
        // zistí, či sa jedná presne o ten keyword, ktorý je v enum
        CU_ASSERT_EQUAL(t.keyword, expected_keywords[i]);
        printf("line %d type %d KW %d [%s]\n", t.line, t.type, t.keyword, t.value);
    }
}

void test_statement(void) {
    tKeyword expected_keywords[] = {KW_var, KW_0, KW_0, KW_Int, KW_0, KW_0, KW_0, KW_0, KW_0, KW_0, KW_0, KW_0};
    tType types[] = {T_KEY_WORD, T_IDENTIFIER,T_COLON, T_KEY_WORD, T_EQUALS , T_IDENTIFIER, T_LEFT_PAREN, T_RIGHT_PAREN, T_PLUS, T_INTEGER, T_LF, T_EOF};
    set_input_string("var variable: Int = parse() + 1\n");
    size_t count = sizeof(expected_keywords) / sizeof(expected_keywords[0]);
    Token t;
    for (int i = 0; i < count; i++){
        init_token(&t);
        int verdict = get_next_token(&t);

        // najprv zistím, či sa podarilo zanalizovať Key Word zo stringu (stdin)
        CU_ASSERT_EQUAL(verdict, 0);
        CU_ASSERT_EQUAL(t.keyword, expected_keywords[i]);
        printf("%d - %d\n", t.type, types[i]);
        CU_ASSERT_EQUAL(t.type, types[i]);
    }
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
    if (NULL == CU_add_test(pSuite, "test_statement",test_statement )) {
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
