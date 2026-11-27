// LLM Prompt pro precedenční tabulku
//
// explain the concepts then so that i understand what and how to rewrite it.
// Explain it thoroughly. use visuals if wanted to explain it better, even
// whatever this UI is capable of, it should be possible to create some
// interactive visuals here
//
// Po dlouhe dobe nechapani
//
// Give me a PoC of the impl so that i understand how it's meant to be impl'd

// strdup pro praci s clang misto gcc
#define _POSIX_C_SOURCE 200809L

/**
 * @file while_if_condition.c
 * @author Dominik Hráček <xhraced00>
 * @brief Parser těl a výrazů
 */

#include "errors.h"
#include "parser.h"
#include "scanner.h"
#include <stdlib.h>
#include <string.h>

/**
 * @brief Zkontroluje, zda je token koncem řádku
 *
 * @param token Kontrolovaný token
 * @return 0, pokud token není koncem řádku, jinak nenulová
 */
static int is_line_end(Token *token) {
    return token->type == T_LF || token->type == T_SEMICOLON;
}

/**
 * @brief Zkontroluje, zda je token zavírací závorkou nebo čárkou
 *
 * @param token Kontrolovaný token
 * @return 0, pokud token není zavírací závorkou ani čárkou, jinak nenulová
 */
static int is_close_paren_or_comma(Token *token) {
    return token->type == T_RIGHT_PAREN || token->type == T_COMMA;
}

/**
 * @brief Terminál precedenční tabulky
 *
 * Operandy (identifikátory, literály) sdílejí terminál Terminal_Identifier,
 * Terminal_Dollar označuje konec výrazu
 */
typedef enum {
    Terminal_Multiplication, /**< `*` a `/` */
    Terminal_Addition,       /**< `+` a `-` */
    Terminal_Relational,     /**< `<`, `<=`, `>` a `>=` */
    Terminal_Equality,       /**< `==` a `!=` */
    Terminal_And,            /**< `&&` */
    Terminal_Or,             /**< `||` */
    Terminal_Not,            /**< `!` */
    Terminal_OpenParen,      /**< `(` */
    Terminal_CloseParen,     /**< `)` */
    Terminal_Identifier,     /**< Identifikátor nebo literál */
    Terminal_Dollar,         /**< Konec výrazu - ukončující token nebo T_EOF */
} Terminal;

/** Počet terminálů, velikost precedenční tabulky */
#define TERMINAL_COUNT 11

/**
 * @brief Převede operaci na její terminál v precedenční tabulce
 *
 * @param operation Operace
 * @return Terminál operace
 */
static Terminal terminal_from_operation(Operation operation) {
    switch (operation) {
    case Operation_Multiplication:
    case Operation_Division:
        return Terminal_Multiplication;
    case Operation_Addition:
    case Operation_Subtraction:
        return Terminal_Addition;
    case Operation_Less:
    case Operation_LessEqual:
    case Operation_Greater:
    case Operation_GreaterEqual:
        return Terminal_Relational;
    case Operation_Equal:
    case Operation_NotEqual:
        return Terminal_Equality;
    case Operation_And:
        return Terminal_And;
    case Operation_Or:
        return Terminal_Or;
    }
    return Terminal_Dollar;
}

/**
 * @brief Převede token na jeho terminál v precedenční tabulce
 *
 * @param token Kontrolovaný token
 * @param terminal Výsledný terminál
 * @return 0, pokud token může být součástí výrazu, jinak nenulová
 */
static int terminal_from_token(Token *token, Terminal *terminal) {
    switch (token->type) {
    case T_MULTIPLY:
    case T_DIVIDED:
        *terminal = Terminal_Multiplication;
        return 0;
    case T_PLUS:
    case T_MINUS:
        *terminal = Terminal_Addition;
        return 0;
    case T_LESS:
    case T_LESS_EQUAL:
    case T_GREATER:
    case T_GREATER_EQUAL:
        *terminal = Terminal_Relational;
        return 0;
    case T_IS_EQUAL:
    case T_IS_NOT_EQUAL:
        *terminal = Terminal_Equality;
        return 0;
    case T_AND:
        *terminal = Terminal_And;
        return 0;
    case T_OR:
        *terminal = Terminal_Or;
        return 0;
    case T_BANG:
        *terminal = Terminal_Not;
        return 0;
    case T_LEFT_PAREN:
        *terminal = Terminal_OpenParen;
        return 0;
    case T_RIGHT_PAREN:
        *terminal = Terminal_CloseParen;
        return 0;
    case T_IDENTIFIER:
    case T_INTEGER:
    case T_DOUBLE:
    case T_STRING:
        *terminal = Terminal_Identifier;
        return 0;
    default:
        return 1;
    }
}

/** Tag pro StackItem */
typedef enum {
    StackItem_Identifier,  /**< Operand i s jeho hodnotou */
    StackItem_Operation,   /**< Operace */
    StackItem_Bang,        /**< `!` */
    StackItem_OpenParen,   /**< `(` */
    StackItem_CloseParen,  /**< `)` */
    StackItem_NonTerminal, /**< Již zredukovaný (pod)výraz */
} StackItemTag;

/**
 * @brief Položka zásobníku výrazu
 */
typedef struct {
    StackItemTag tag; /**< Který člen union je v užití */
    union {
        struct {
            ArithmeticPart part;
        } Identifier;
        struct {
            Operation operation;
        } Operation;
        struct {
            ArithmeticPart part;
        } NonTerminal;
    };
} StackItem;

/**
 * @brief Zásobník výrazu
 *
 * Obsahuje `length` položek a má místo pro `capacity` položek.
 * Kapacita je 8 po první položce a zdvojnásobí se pokaždé,
 * když je zásobník plný
 */
typedef struct {
    StackItem *items; /**< Položky */
    int length;       /**< Počet uložených položek */
    int capacity;     /**< Počet položek, které se vejdou */
} Stack;

/**
 * @brief Vrátí terminál položky zásobníku
 *
 * @param item Položka zásobníku
 * @param terminal Výsledný terminál
 * @return 0 pro terminál, nenulovou pro nonterminál
 */
static int stack_item_terminal(StackItem *item, Terminal *terminal) {
    switch (item->tag) {
    case StackItem_Identifier:
        *terminal = Terminal_Identifier;
        return 0;
    case StackItem_Operation:
        *terminal = terminal_from_operation(item->Operation.operation);
        return 0;
    case StackItem_Bang:
        *terminal = Terminal_Not;
        return 0;
    case StackItem_OpenParen:
        *terminal = Terminal_OpenParen;
        return 0;
    case StackItem_CloseParen:
        *terminal = Terminal_CloseParen;
        return 0;
    case StackItem_NonTerminal:
        return 1;
    }
    return 1;
}

/**
 * @brief Zjistí, zda je na zásobníku neuzavřená otevřená závorka
 *
 * @param stack Zásobník
 * @return Nenulovou, pokud na zásobníku je StackItem_OpenParen
 */
static int stack_has_open_paren(Stack *stack) {
    for (long i = 0; i < stack->length; i++) {
        if (stack->items[i].tag == StackItem_OpenParen) {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Vloží položku na vrchol zásobníku
 *
 * @param self Zásobník
 * @param item Vkládaná položka
 * @return 0 při úspěchu, INTERNAL_ERROR v případě chyby alokace
 */
static int stack_push(Stack *self, StackItem item) {
    if (self->length >= self->capacity) {
        int new_capacity = self->capacity == 0 ? 8 : self->capacity * 2;
        StackItem *new_items =
            realloc(self->items, (size_t)new_capacity * sizeof(StackItem));
        if (new_items == NULL) {
            return INTERNAL_ERROR;
        }
        self->items = new_items;
        self->capacity = new_capacity;
    }
    self->items[self->length] = item;
    self->length += 1;
    return 0;
}

/**
 * @brief Uvolní položku zásobníku
 *
 * @param item Položka zásobníku
 */
static void free_stack_item(StackItem *item) {
    switch (item->tag) {
    case StackItem_Identifier:
        free_arithmetic_part(&item->Identifier.part);
        break;
    case StackItem_NonTerminal:
        free_arithmetic_part(&item->NonTerminal.part);
        break;
    default:
        break;
    }
}

/**
 * @brief Uvolní zásobník včetně všech položek
 *
 * @param stack Zásobník
 */
static void free_stack(Stack *stack) {
    for (long i = 0; i < stack->length; i++) {
        free_stack_item(&stack->items[i]);
    }
    free(stack->items);
    stack->items = NULL;
    stack->length = 0;
    stack->capacity = 0;
}

/**
 * @brief Vztah mezi terminálem na vrcholu zásobníku a příchozím terminálem
 */
typedef enum {
    Precedence_Less,    /**< Terminál se uloží na zásobník */
    Precedence_Equal,   /**< Odpovídající si závorky */
    Precedence_Greater, /**< Redukuje se vrchol zásobníku */
    Precedence_Empty,   /**< Neplatný výraz */
} Precedence;

/**
 * @brief Precedenční tabulka
 *
 * Řádky jsou terminál na vrcholu zásobníku, sloupce příchozí terminál.
 * Tabulka určuje prioritu operací (`!` před `*` `/` před `+` `-` před
 * relačními před rovnostními před `&&` před `||`) a levou asociativitu
 * všech operací
 */
static Precedence PRECEDENCE_TABLE[TERMINAL_COUNT][TERMINAL_COUNT] = {
    /* Mul   */ {Precedence_Greater, Precedence_Greater, Precedence_Greater,
                 Precedence_Greater, Precedence_Greater, Precedence_Greater,
                 Precedence_Less, Precedence_Less, Precedence_Greater,
                 Precedence_Less, Precedence_Greater},
    /* Add   */
    {Precedence_Less, Precedence_Greater, Precedence_Greater,
     Precedence_Greater, Precedence_Greater, Precedence_Greater,
     Precedence_Less, Precedence_Less, Precedence_Greater, Precedence_Less,
     Precedence_Greater},
    /* Rel   */
    {Precedence_Less, Precedence_Less, Precedence_Empty, Precedence_Empty,
     Precedence_Greater, Precedence_Greater, Precedence_Less, Precedence_Less,
     Precedence_Greater, Precedence_Less, Precedence_Greater},
    /* Eq    */
    {Precedence_Less, Precedence_Less, Precedence_Empty, Precedence_Empty,
     Precedence_Greater, Precedence_Greater, Precedence_Less, Precedence_Less,
     Precedence_Greater, Precedence_Less, Precedence_Greater},
    /* And   */
    {Precedence_Less, Precedence_Less, Precedence_Less, Precedence_Less,
     Precedence_Greater, Precedence_Greater, Precedence_Less, Precedence_Less,
     Precedence_Greater, Precedence_Less, Precedence_Greater},
    /* Or    */
    {Precedence_Less, Precedence_Less, Precedence_Less, Precedence_Less,
     Precedence_Less, Precedence_Greater, Precedence_Less, Precedence_Less,
     Precedence_Greater, Precedence_Less, Precedence_Greater},
    /* Not   */
    {Precedence_Greater, Precedence_Greater, Precedence_Greater,
     Precedence_Greater, Precedence_Greater, Precedence_Greater,
     Precedence_Less, Precedence_Less, Precedence_Greater, Precedence_Less,
     Precedence_Greater},
    /* Open  */
    {Precedence_Less, Precedence_Less, Precedence_Less, Precedence_Less,
     Precedence_Less, Precedence_Less, Precedence_Less, Precedence_Less,
     Precedence_Equal, Precedence_Less, Precedence_Empty},
    /* Close */
    {Precedence_Greater, Precedence_Greater, Precedence_Greater,
     Precedence_Greater, Precedence_Greater, Precedence_Greater,
     Precedence_Empty, Precedence_Empty, Precedence_Greater, Precedence_Empty,
     Precedence_Greater},
    /* Id    */
    {Precedence_Greater, Precedence_Greater, Precedence_Greater,
     Precedence_Greater, Precedence_Greater, Precedence_Greater,
     Precedence_Empty, Precedence_Empty, Precedence_Greater, Precedence_Empty,
     Precedence_Greater},
    /* $     */
    {Precedence_Less, Precedence_Less, Precedence_Less, Precedence_Less,
     Precedence_Less, Precedence_Less, Precedence_Less, Precedence_Less,
     Precedence_Empty, Precedence_Less, Precedence_Empty},
};

/**
 * @brief Redukuje vrchol zásobníku o jedno pravidlo
 *
 * Pravidla jsou
 * - `E -> i`
 * - `E -> ( E )`
 * - `E -> ! E`
 * - `E -> E operace E`
 *
 * @param stack Zásobník
 * @return 0 při úspěchu, SYNTACTIC_ANALYSIS_ERROR nebo INTERNAL_ERROR
 * v případě chyby
 */
static int reduce(Stack *stack) {
    if (stack->length < 1) {
        return SYNTACTIC_ANALYSIS_ERROR;
    }
    StackItem item = stack->items[--stack->length];
    switch (item.tag) {
    // E -> i
    case StackItem_Identifier:
        item.tag = StackItem_NonTerminal;
        item.NonTerminal.part = item.Identifier.part;
        break;
    // E -> ( E )
    case StackItem_CloseParen: {
        if (stack->length < 1 ||
            stack->items[stack->length - 1].tag != StackItem_NonTerminal) {
            return SYNTACTIC_ANALYSIS_ERROR;
        }
        StackItem inner = stack->items[--stack->length];
        if (stack->length < 1 ||
            stack->items[stack->length - 1].tag != StackItem_OpenParen) {
            free_arithmetic_part(&inner.NonTerminal.part);
            return SYNTACTIC_ANALYSIS_ERROR;
        }
        stack->length -= 1;
        item.tag = StackItem_NonTerminal;
        item.NonTerminal.part = inner.NonTerminal.part;
        break;
    }
    // E -> E operace E
    case StackItem_NonTerminal: {
        // E -> ! E
        if (stack->length >= 1 &&
            stack->items[stack->length - 1].tag == StackItem_Bang) {
            stack->length -= 1;
            ArithmeticPart *operand = malloc(sizeof(ArithmeticPart));
            if (operand == NULL) {
                free_arithmetic_part(&item.NonTerminal.part);
                return INTERNAL_ERROR;
            }
            *operand = item.NonTerminal.part;
            item.NonTerminal.part.tag = ArithmeticPart_Not;
            item.NonTerminal.part.Not.operand = operand;
            break;
        }
        if (stack->length < 1 ||
            stack->items[stack->length - 1].tag != StackItem_Operation) {
            free_arithmetic_part(&item.NonTerminal.part);
            return SYNTACTIC_ANALYSIS_ERROR;
        }
        Operation operation = stack->items[--stack->length].Operation.operation;
        if (stack->length < 1 ||
            stack->items[stack->length - 1].tag != StackItem_NonTerminal) {
            free_arithmetic_part(&item.NonTerminal.part);
            return SYNTACTIC_ANALYSIS_ERROR;
        }
        StackItem left_side_item = stack->items[--stack->length];
        ArithmeticPart *left_side = malloc(sizeof(ArithmeticPart));
        ArithmeticPart *right_side = malloc(sizeof(ArithmeticPart));
        if (left_side == NULL || right_side == NULL) {
            free(left_side);
            free(right_side);
            free_arithmetic_part(&left_side_item.NonTerminal.part);
            free_arithmetic_part(&item.NonTerminal.part);
            return INTERNAL_ERROR;
        }
        *left_side = left_side_item.NonTerminal.part;
        *right_side = item.NonTerminal.part;
        item.tag = StackItem_NonTerminal;
        item.NonTerminal.part.tag = ArithmeticPart_Operation;
        item.NonTerminal.part.Operation.operation = operation;
        item.NonTerminal.part.Operation.left_side = left_side;
        item.NonTerminal.part.Operation.right_side = right_side;
        break;
    }
    default:
        return SYNTACTIC_ANALYSIS_ERROR;
    }
    if (stack_push(stack, item) != 0) {
        free_stack_item(&item);
        return INTERNAL_ERROR;
    }
    return 0;
}

static int parse_operand(Parser *self, Token *token,
                         ArithmeticPart *arithmetic_part);

/**
 * @brief Sestaví řádek v těle
 *
 * Funkce sama o sobě mnoho nesestavuje. Na základě prvního tokenu
 * určí, jaký typ řádku zpracovává, a zavolá odpovídající parser.
 *
 * @param self Parser
 * @param next První token řádku
 * @param ast_part Sestavený řádek
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR
 * nebo INTERNAL_ERROR v případě chyby
 */
static int parse_body_part(Parser *self, Token *next, AstPart *ast_part) {
    switch (next->type) {
    case T_INTEGER:
        ast_part->tag = Statement;
        ast_part->Statement.left_side = NULL;
        ast_part->Statement.right_side.tag = ArithmeticPart_Int;
        ast_part->Statement.right_side.Int.value =
            (int)strtol(next->value, NULL, 10);
        return 0;
    case T_DOUBLE:
        ast_part->tag = Statement;
        ast_part->Statement.left_side = NULL;
        ast_part->Statement.right_side.tag = ArithmeticPart_Double;
        ast_part->Statement.right_side.Double.value = strtof(next->value, NULL);
        return 0;
    case T_STRING:
        ast_part->tag = Statement;
        ast_part->Statement.left_side = NULL;
        ast_part->Statement.right_side.tag = ArithmeticPart_String;
        ast_part->Statement.right_side.String.value = strdup(next->value);
        if (ast_part->Statement.right_side.String.value == NULL) {
            return INTERNAL_ERROR;
        }
        return 0;
    case T_LEFT_PAREN: {
        Token *peeked;
        if (peek_token(self, &peeked) != 0) {
            return LEXICAL_ANALYSIS_ERROR;
        }
        if (peeked->type == T_RIGHT_PAREN) {
            Token close_paren;
            if (next_token(self, &close_paren) != 0) {
                return LEXICAL_ANALYSIS_ERROR;
            }
            free_token(&close_paren);
            ast_part->tag = Statement;
            ast_part->Statement.left_side = NULL;
            ast_part->Statement.right_side.tag = ArithmeticPart_Unit;
            return 0;
        }
        return SYNTACTIC_ANALYSIS_ERROR;
    }
    case T_IDENTIFIER: {
        StatementBeginning statement_beginning;
        statement_beginning.tag = StatementBeginning_Identifier;
        statement_beginning.Identifier.name = next->value;
        return parse_statement(self, statement_beginning, ast_part);
    }
    case T_KEY_WORD:
        switch (next->keyword) {
        case KW_if:
            ast_part->tag = If;
            return parse_if(self, &ast_part->If);
        case KW_return: {
            ast_part->tag = Return;
            // samostatný return vrací ()
            Token *peeked;
            if (peek_token(self, &peeked) != 0) {
                return LEXICAL_ANALYSIS_ERROR;
            }
            if (peeked->type == T_LF || peeked->type == T_SEMICOLON) {
                ast_part->Return.expression.tag = ArithmeticPart_Unit;
                return 0;
            }
            return parse_arithmetics(self, NULL, is_line_end,
                                     &ast_part->Return.expression);
        }
        case KW_val:
        case KW_var: {
            StatementBeginning statement_beginning;
            statement_beginning.tag = StatementBeginning_Mutability;
            statement_beginning.Mutability.mut = next->keyword == KW_var;
            return parse_statement(self, statement_beginning, ast_part);
        }
        case KW_while:
            return parse_while(self, ast_part);
        default:
            return SYNTACTIC_ANALYSIS_ERROR;
        }
    default:
        return SYNTACTIC_ANALYSIS_ERROR;
    }
}

int parse_body(Parser *self, short closing_indent, Ast *body) {
    int status;
    body->parts = NULL;
    body->length = 0;
    body->capacity = 0;

    Token *peeked;
    if (peek_token(self, &peeked) != 0) {
        free_ast_vec(body);
        return LEXICAL_ANALYSIS_ERROR;
    }
    if (peeked->type == T_LF || peeked->type == T_SEMICOLON) {
        Token end_of_statement;
        if (next_token(self, &end_of_statement) != 0) {
            free_ast_vec(body);
            return LEXICAL_ANALYSIS_ERROR;
        }
        free_token(&end_of_statement);
    }
    while (peeked->type == T_INDENT || peeked->type == T_DEDENT) {
        Token indent_token;
        if (next_token(self, &indent_token) != 0) {
            free_ast_vec(body);
            return LEXICAL_ANALYSIS_ERROR;
        }
        if (indent_token.type == T_INDENT) {
            self->indent += 1;
        } else {
            self->indent -= 1;
        }
        free_token(&indent_token);
        if (peek_token(self, &peeked) != 0) {
            free_ast_vec(body);
            return LEXICAL_ANALYSIS_ERROR;
        }
    }

    while (self->indent > closing_indent) {
        Token next;
        if (next_token(self, &next) != 0) {
            free_ast_vec(body);
            return LEXICAL_ANALYSIS_ERROR;
        }
        if (next.type == T_EOF) {
            free_token(&next);
            break;
        }
        if (next.type == T_LF || next.type == T_SEMICOLON) {
            free_token(&next);
            continue;
        }
        if (next.type == T_INDENT || next.type == T_DEDENT) {
            if (next.type == T_INDENT) {
                self->indent += 1;
            } else {
                self->indent -= 1;
            }
            free_token(&next);
            continue;
        }

        AstPart body_part;
        status = parse_body_part(self, &next, &body_part);
        free_token(&next);
        if (status != 0) {
            free_ast_vec(body);
            return status;
        }
        if (ast_vec_push(body, body_part) != 0) {
            free_ast_part(&body_part);
            free_ast_vec(body);
            return INTERNAL_ERROR;
        }
    }
    return 0;
}

/**
 * @brief Sestaví záporný číselný literál
 *
 * Token `-` v pozici operandu musí následovat celé nebo desetinné číslo
 *
 * @param self Parser
 * @param arithmetic_part Sestavený literál
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR
 * nebo INTERNAL_ERROR v případě chyby
 */
static int parse_negative_literal(Parser *self,
                                  ArithmeticPart *arithmetic_part) {
    int status;
    Token minus;
    if (next_token(self, &minus) != 0) {
        return LEXICAL_ANALYSIS_ERROR;
    }
    free_token(&minus);
    Token literal;
    if (next_token(self, &literal) != 0) {
        return LEXICAL_ANALYSIS_ERROR;
    }
    if (literal.type != T_INTEGER && literal.type != T_DOUBLE) {
        free_token(&literal);
        return SYNTACTIC_ANALYSIS_ERROR;
    }
    status = parse_operand(self, &literal, arithmetic_part);
    free_token(&literal);
    if (status != 0) {
        return status;
    }
    if (arithmetic_part->tag == ArithmeticPart_Int) {
        arithmetic_part->Int.value = -arithmetic_part->Int.value;
    } else {
        arithmetic_part->Double.value = -arithmetic_part->Double.value;
    }
    return 0;
}

int parse_arithmetics(Parser *self, char *precalculated_left_side,
                      int (*breaking_token_condition)(Token *),
                      ArithmeticPart *arithmetic_part) {
    int status;
    Stack stack = {.items = NULL, .length = 0, .capacity = 0};
    if (precalculated_left_side != NULL) {
        Token identifier_token;
        identifier_token.type = T_IDENTIFIER;
        identifier_token.keyword = KW_0;
        identifier_token.value = strdup(precalculated_left_side);
        if (identifier_token.value == NULL) {
            return INTERNAL_ERROR;
        }
        identifier_token.line = 0;
        identifier_token.length = strlen(identifier_token.value);
        identifier_token.capacity = identifier_token.length + 1;
        ArithmeticPart part;
        status = parse_operand(self, &identifier_token, &part);
        free_token(&identifier_token);
        if (status != 0) {
            return status;
        }
        StackItem item;
        item.tag = StackItem_Identifier;
        item.Identifier.part = part;
        if (stack_push(&stack, item) != 0) {
            free_arithmetic_part(&part);
            return INTERNAL_ERROR;
        }
    }

    while (1) {
        Token *peeked;
        if (peek_token(self, &peeked) != 0) {
            free_stack(&stack);
            return LEXICAL_ANALYSIS_ERROR;
        }
        // zavírací závorka, která patří otevřené závorce na zásobníku,
        // je součástí výrazu, ne ukončujícího tokenu
        int close_paren_on_stack =
            peeked->type == T_RIGHT_PAREN && stack_has_open_paren(&stack);
        Terminal incoming;
        if (peeked->type == T_EOF ||
            (breaking_token_condition(peeked) && !close_paren_on_stack)) {
            incoming = Terminal_Dollar;
        } else if (terminal_from_token(peeked, &incoming) != 0) {
            free_stack(&stack);
            return SYNTACTIC_ANALYSIS_ERROR;
        }
        // `-` v pozici operandu je znaménko čísla, ne binární operace
        if (peeked->type == T_MINUS &&
            (stack.length == 0 ||
             stack.items[stack.length - 1].tag == StackItem_Operation ||
             stack.items[stack.length - 1].tag == StackItem_Bang ||
             stack.items[stack.length - 1].tag == StackItem_OpenParen)) {
            StackItem item;
            item.tag = StackItem_Identifier;
            status = parse_negative_literal(self, &item.Identifier.part);
            if (status != 0) {
                free_stack(&stack);
                return status;
            }
            if (stack_push(&stack, item) != 0) {
                free_stack_item(&item);
                free_stack(&stack);
                return INTERNAL_ERROR;
            }
            continue;
        }
        Terminal top = Terminal_Dollar;
        for (long i = stack.length - 1; i >= 0; i--) {
            Terminal candidate;
            if (stack_item_terminal(&stack.items[i], &candidate) == 0) {
                top = candidate;
                break;
            }
        }

        if (incoming == Terminal_Dollar && top == Terminal_Dollar) {
            break;
        }

        Precedence precedence = PRECEDENCE_TABLE[top][incoming];
        if (precedence == Precedence_Less || precedence == Precedence_Equal) {
            Token token;
            if (next_token(self, &token) != 0) {
                free_stack(&stack);
                return LEXICAL_ANALYSIS_ERROR;
            }
            StackItem item;
            switch (incoming) {
            case Terminal_OpenParen: {
                Token *after_open_peeked;
                if (peek_token(self, &after_open_peeked) != 0) {
                    free_stack(&stack);
                    return LEXICAL_ANALYSIS_ERROR;
                }
                if (after_open_peeked->type == T_RIGHT_PAREN) {
                    Token close_paren;
                    if (next_token(self, &close_paren) != 0) {
                        free_stack(&stack);
                        return LEXICAL_ANALYSIS_ERROR;
                    }
                    free_token(&close_paren);
                    item.tag = StackItem_Identifier;
                    item.Identifier.part.tag = ArithmeticPart_Unit;
                } else {
                    item.tag = StackItem_OpenParen;
                }
                break;
            }
            case Terminal_CloseParen:
                item.tag = StackItem_CloseParen;
                break;
            case Terminal_Not:
                item.tag = StackItem_Bang;
                break;
            case Terminal_Identifier:
                item.tag = StackItem_Identifier;
                status = parse_operand(self, &token, &item.Identifier.part);
                if (status != 0) {
                    free_token(&token);
                    free_stack(&stack);
                    return status;
                }
                break;
            default:
                item.tag = StackItem_Operation;
                if (operation_from_token(&token, &item.Operation.operation) !=
                    0) {
                    free_token(&token);
                    free_stack(&stack);
                    return SYNTACTIC_ANALYSIS_ERROR;
                }
                break;
            }
            free_token(&token);
            if (stack_push(&stack, item) != 0) {
                free_stack_item(&item);
                free_stack(&stack);
                return INTERNAL_ERROR;
            }
        } else if (precedence == Precedence_Greater) {
            status = reduce(&stack);
            if (status != 0) {
                free_stack(&stack);
                return status;
            }
        } else {
            free_stack(&stack);
            return SYNTACTIC_ANALYSIS_ERROR;
        }
    }

    if (stack.length != 1 || stack.items[0].tag != StackItem_NonTerminal) {
        free_stack(&stack);
        return SYNTACTIC_ANALYSIS_ERROR;
    }
    *arithmetic_part = stack.items[0].NonTerminal.part;
    free(stack.items);
    return 0;
}

/**
 * @brief Sestaví jeden operand výrazu
 *
 * Operand je identifikátor, literál nebo volání funkce. Argumenty volání
 * funkce se sestavují rekurzivně pomocí parse_arithmetics()
 *
 * @param self Parser
 * @param token Token operandu
 * @param arithmetic_part Sestavený operand, při úspěchu vlastněný
 * volajícím kódem
 * @return 0 při úspěchu, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR
 * nebo INTERNAL_ERROR v případě chyby
 */
static int parse_operand(Parser *self, Token *token,
                         ArithmeticPart *arithmetic_part) {
    int status;
    switch (token->type) {
    case T_IDENTIFIER: {
        if (strcmp(token->value, "true") == 0) {
            arithmetic_part->tag = ArithmeticPart_Boolean;
            arithmetic_part->Boolean.value = 1;
            return 0;
        }
        if (strcmp(token->value, "false") == 0) {
            arithmetic_part->tag = ArithmeticPart_Boolean;
            arithmetic_part->Boolean.value = 0;
            return 0;
        }
        Token *peeked;
        if (peek_token(self, &peeked) != 0) {
            return LEXICAL_ANALYSIS_ERROR;
        }
        if (peeked->type == T_LEFT_PAREN) {
            Token open_paren;
            if (next_token(self, &open_paren) != 0) {
                return LEXICAL_ANALYSIS_ERROR;
            }
            free_token(&open_paren);

            FunctionCallArguments args = {
                .items = NULL, .length = 0, .capacity = 0};
            while (1) {
                if (peek_token(self, &peeked) != 0) {
                    free_function_call_arguments(&args);
                    return LEXICAL_ANALYSIS_ERROR;
                }
                if (peeked->type == T_EOF || peeked->type == T_RIGHT_PAREN) {
                    break;
                }
                ArithmeticPart *arg = malloc(sizeof(ArithmeticPart));
                if (arg == NULL) {
                    free_function_call_arguments(&args);
                    return INTERNAL_ERROR;
                }
                status =
                    parse_arithmetics(self, NULL, is_close_paren_or_comma, arg);
                if (status != 0) {
                    free(arg);
                    free_function_call_arguments(&args);
                    return status;
                }
                if (peek_token(self, &peeked) != 0) {
                    free_arithmetic_part(arg);
                    free(arg);
                    free_function_call_arguments(&args);
                    return LEXICAL_ANALYSIS_ERROR;
                }
                if (peeked->type == T_COMMA) {
                    Token comma;
                    if (next_token(self, &comma) != 0) {
                        free_arithmetic_part(arg);
                        free(arg);
                        free_function_call_arguments(&args);
                        return LEXICAL_ANALYSIS_ERROR;
                    }
                    int comma_line = comma.line;
                    free_token(&comma);
                    if (peek_token(self, &peeked) != 0) {
                        free_arithmetic_part(arg);
                        free(arg);
                        free_function_call_arguments(&args);
                        return LEXICAL_ANALYSIS_ERROR;
                    }
                    if (peeked->type == T_EOF ||
                        (peeked->line == comma_line && peeked->type != T_LF &&
                         peeked->type != T_INDENT && peeked->type != T_DEDENT &&
                         peeked->type != T_IDENTIFIER &&
                         peeked->type != T_INTEGER &&
                         peeked->type != T_DOUBLE && peeked->type != T_STRING &&
                         peeked->type != T_LEFT_PAREN &&
                         peeked->type != T_MINUS && peeked->type != T_BANG)) {
                        free_arithmetic_part(arg);
                        free(arg);
                        free_function_call_arguments(&args);
                        return SYNTACTIC_ANALYSIS_ERROR;
                    }
                }
                FunctionCallArgument argument;
                if (arg->tag == ArithmeticPart_Identifier) {
                    argument.name = arg->Identifier.name;
                    argument.data_type = NULL;
                    free(arg);
                } else {
                    argument.name = NULL;
                    argument.data_type = arg;
                }
                if (function_call_arguments_push(&args, argument) != 0) {
                    free(argument.name);
                    if (argument.data_type != NULL) {
                        free_arithmetic_part(argument.data_type);
                        free(argument.data_type);
                    }
                    free_function_call_arguments(&args);
                    return INTERNAL_ERROR;
                }
            }
            Token close_paren_end_of_args;
            if (next_token(self, &close_paren_end_of_args) != 0) {
                free_function_call_arguments(&args);
                return LEXICAL_ANALYSIS_ERROR;
            }
            free_token(&close_paren_end_of_args);
            arithmetic_part->tag = ArithmeticPart_FunctionCall;
            arithmetic_part->FunctionCall.name = strdup(token->value);
            if (arithmetic_part->FunctionCall.name == NULL) {
                free_function_call_arguments(&args);
                return INTERNAL_ERROR;
            }
            arithmetic_part->FunctionCall.arguments = args;
        } else {
            arithmetic_part->tag = ArithmeticPart_Identifier;
            arithmetic_part->Identifier.name = strdup(token->value);
            if (arithmetic_part->Identifier.name == NULL) {
                return INTERNAL_ERROR;
            }
        }
        return 0;
    }
    case T_INTEGER:
        arithmetic_part->tag = ArithmeticPart_Int;
        arithmetic_part->Int.value = (int)strtol(token->value, NULL, 10);
        return 0;
    case T_DOUBLE:
        arithmetic_part->tag = ArithmeticPart_Double;
        arithmetic_part->Double.value = strtof(token->value, NULL);
        return 0;
    case T_STRING:
        arithmetic_part->tag = ArithmeticPart_String;
        arithmetic_part->String.value = strdup(token->value);
        if (arithmetic_part->String.value == NULL) {
            return INTERNAL_ERROR;
        }
        return 0;
    default:
        return SYNTACTIC_ANALYSIS_ERROR;
    }
}
