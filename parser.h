/**
 * @file parser.h
 * @author Dominik Hráček <xhraced00>
 * @brief Parser data structures and declarations of all parser functions.
 *
 * The parser reads tokens from the scanner and builds an abstract syntax tree
 * (AST) out of them.
 *
 * Enums with data are represented as tagged unions: a struct holding a `tag`
 * and an anonymous union, of which only the member named after the tag is in
 * use. This makes it easy to know which variant is currently stored.
 *
 * Functions that can fail return an int: 0 on success, 1 on error.
 */

#ifndef PARSER_H
#define PARSER_H

#include "scanner.h"
#include <iso646.h>
#include <stdlib.h>

typedef struct VariableDataType VariableDataType;

typedef struct ArithmeticPart ArithmeticPart;

/**
 * @brief Data type of a variable or a parameter, without knowing its value.
 */
typedef enum {
    DataType_Any,     /**< Catch-all, every data type matches it */
    DataType_Int,     /**< Integer */
    DataType_String,  /**< String */
    DataType_Double,  /**< Floating point number */
    DataType_Boolean, /**< Boolean */
    DataType_Unit,    /**< Data type of a function that returns no value */
} DataType;

/**
 * @brief A parameter in a function signature.
 *
 * `x: Int` in a function signature is parsed as `name == "x"` and
 * `*data_type == DataType_Int`.
 */
typedef struct {
    char *name;          /**< Name of the parameter, NULL for built-ins */
    DataType *data_type; /**< Heap allocated data type of the parameter */
} FunctionSignatureArgument;

/**
 * @brief A dynamic array of all parameters of a function signature.
 *
 * It holds `length` items and has room for `capacity` items. The capacity is 8
 * after the first push and doubles every time the array is full.
 */
typedef struct {
    FunctionSignatureArgument *items; /**< The parameters */
    int length;                       /**< Number of stored parameters */
    int capacity;                     /**< Number of parameters that fit */
} FunctionSignatureArguments;

/**
 * @brief A function signature.
 *
 * It holds whether the function is `@main`, its name, its parameters and its
 * return type.
 */
typedef struct {
    int is_main;                     /**< Non-zero for the `@main` function */
    char *name;                      /**< Name of the function */
    FunctionSignatureArguments args; /**< Parameters of the function */
    DataType return_type;            /**< Data type the function returns */
} FunctionSignature;

/**
 * @brief An argument in a function call.
 *
 * When the argument is a bare identifier, e.g. `x` in `print(x)`, `name` holds
 * the identifier and `data_type` is NULL, because the data type of a variable
 * is not known during syntactic analysis, only during semantic analysis.
 * Otherwise, e.g. `"arg"` in `print("arg")`, `name` is NULL and `data_type`
 * holds the parsed expression.
 */
typedef struct {
    char *name;                /**< Passed identifier, or NULL */
    ArithmeticPart *data_type; /**< Passed expression, or NULL */
} FunctionCallArgument;

/**
 * @brief A dynamic array of all arguments of a function call.
 *
 * It grows like FunctionSignatureArguments.
 */
typedef struct {
    FunctionCallArgument *items; /**< The arguments */
    int length;                  /**< Number of stored arguments */
    int capacity;                /**< Number of arguments that fit */
} FunctionCallArguments;

/**
 * @brief The symbol table with all variable and function names.
 */
typedef struct Symtable Symtable;

typedef struct AstPart AstPart;

/**
 * @brief A dynamic array of AstPart, i.e. the whole AST or a body of a
 * function, an if, an else or a while loop.
 *
 * It holds `length` parts and has room for `capacity` parts. The capacity is 8
 * after the first push and doubles every time the array is full.
 */
typedef struct {
    AstPart *parts; /**< The parts */
    int length;     /**< Number of stored parts */
    int capacity;   /**< Number of parts that fit */
} Ast;

/**
 * @brief Precedence of an opening parenthesis.
 *
 * It is bigger than the precedence of any operation, so nothing can end an
 * expression that is parsed with it, except for its breaking token.
 */
#define OPEN_PAREN_PRECEDENCE (255)

/**
 * @brief The state of the parser while the source code is being parsed.
 *
 * The parser advances the scanner as it parses and owns the symtable. Only
 * function signatures are inserted into the symtable during parsing. This
 * allows indirect recursion, where A calls B and B calls A: one of them is
 * necessarily lower in the source code, so both have to be known before the
 * semantic analysis.
 */
typedef struct {
    Ast ast;            /**< The AST built so far */
    Token peeked;       /**< The token read by peek_token() */
    int peeked_status;  /**< Scanner status of the peeked token */
    int has_peeked;     /**< Non-zero if a token is peeked */
    short indent;       /**< Current indentation level */
    Symtable *symtable; /**< Symbol table with all found names */
    short main_found;   /**< Number of `@main` functions found */
} Parser;

/**
 * @brief What a statement begins with.
 */
typedef enum {
    StatementBeginning_Identifier, /**< An identifier, not a definition */
    StatementBeginning_Mutability, /**< The `var` or `val` keyword */
} StatementBeginningTag;

/**
 * @brief The beginning of a statement and its information.
 *
 * A statement begins either with an identifier, i.e. it is the assignment to
 * a variable or a function call, or with `var`/`val`, i.e. it defines a
 * variable.
 */
typedef struct {
    StatementBeginningTag tag; /**< Which member of the union is in use */
    union {
        /** The name used by the identifier */
        struct {
            char *name;
        } Identifier;

        /** The mutability specified: non-zero for `var`, zero for `val` */
        struct {
            int mut;
        } Mutability;
    };
} StatementBeginning;

/**
 * @brief Tag of DataTypeWithValue.
 */
typedef enum {
    DataTypeWithValue_Int,     /**< Integer */
    DataTypeWithValue_String,  /**< String */
    DataTypeWithValue_Double,  /**< Floating point number */
    DataTypeWithValue_Boolean, /**< Boolean */
    DataTypeWithValue_Unit,    /**< Unit, which has no value */
} DataTypeWithValueTag;

/**
 * @brief A data type together with its value.
 *
 * This is the same as DataType, but the value is known at compile time, e.g.
 * in `var x: Int = 4`.
 */
typedef struct {
    DataTypeWithValueTag tag; /**< Which member of the union is in use */
    union {
        /** Integer value */
        struct {
            int value;
        } Int;

        /** Heap allocated string value */
        struct {
            char *value;
        } String;

        /** Floating point value */
        struct {
            float value;
        } Double;

        /** Boolean value, non-zero for true */
        struct {
            int value;
        } Boolean;
    };
} DataTypeWithValue;

/**
 * @brief Tag of VariableDataType.
 */
typedef enum {
    Known,   /**< The value is known during compilation */
    Unknown, /**< Only the data type is known during compilation */
} VariableDataTypeTag;

/**
 * @brief Whether the data type of a variable is known together with its value
 * during compilation, or only the data type is.
 */
struct VariableDataType {
    VariableDataTypeTag tag; /**< Which member of the union is in use */
    union {
        DataTypeWithValue Known; /**< Data type and its value */
        DataType Unknown;        /**< Data type only */
    };
};

/**
 * @brief An arithmetic, relational or logical operation.
 */
typedef enum {
    Operation_Addition,
    Operation_Subtraction,
    Operation_Multiplication,
    Operation_Division,
    Operation_Less,
    Operation_LessEqual,
    Operation_Greater,
    Operation_GreaterEqual,
    Operation_NotEqual,
    Operation_Equal,
    Operation_Or,
    Operation_And,
} Operation;

/**
 * @brief Tag of ArithmeticPart.
 */
typedef enum {
    ArithmeticPart_Operation,    /**< An operation on two expressions */
    ArithmeticPart_Int,          /**< An integer */
    ArithmeticPart_Double,       /**< A floating point number */
    ArithmeticPart_String,       /**< A string */
    ArithmeticPart_Boolean,      /**< A boolean */
    ArithmeticPart_Identifier,   /**< A variable name */
    ArithmeticPart_FunctionCall, /**< A function call with arguments */
    ArithmeticPart_Unit,         /**< A unit */
} ArithmeticPartTag;

/**
 * @brief An expression with the value associated with it.
 *
 * An expression is a literal, an identifier, a function call or an operation
 * on two other expressions. Once an expression is fully parsed, it is a single
 * nested ArithmeticPart.
 */
struct ArithmeticPart {
    ArithmeticPartTag tag; /**< Which member of the union is in use */
    union {
        /**
         * An operation on two other expressions
         *
         * Both sides are heap allocated, because they can be operations too.
         */
        struct {
            Operation operation;        /**< What is to be performed */
            ArithmeticPart *left_side;  /**< The left side of the operation */
            ArithmeticPart *right_side; /**< The right side of the operation */
        } Operation;

        /** Integer value */
        struct {
            int value;
        } Int;

        /** Floating point value */
        struct {
            float value;
        } Double;

        /** Heap allocated string value */
        struct {
            char *value;
        } String;

        /** Boolean value, non-zero for true */
        struct {
            int value;
        } Boolean;

        /** Name of a variable or a function */
        struct {
            char *name;
        } Identifier;

        /** A call of the function `name` */
        struct {
            char *name;                      /**< Name of the function */
            FunctionCallArguments arguments; /**< Arguments of the call */
        } FunctionCall;
    };
};

/**
 * @brief Tag of StatementLeftSide.
 */
typedef enum {
    StatementLeftSide_VariableDefinition, /**< Starts with `var` or `val` */
    StatementLeftSide_Identifier,         /**< An already defined variable */
} StatementLeftSideTag;

/**
 * @brief The left side of a statement.
 *
 * That is everything on the left of the assignment sign `=`. A statement has
 * either no left side, as an implicit return of a function, or one of these.
 */
typedef struct {
    StatementLeftSideTag tag; /**< Which member of the union is in use */
    union {
        /** A definition of a variable */
        struct {
            char *name;          /**< Name of the variable */
            DataType *data_type; /**< Explicit data type, or NULL if none */
            int mutability;      /**< Non-zero for `var`, zero for `val` */
        } VariableDefinition;

        /** An assignment to an already defined variable */
        struct {
            char *name; /**< Name of the variable */
        } Identifier;
    };
} StatementLeftSide;

typedef struct IfStatement IfStatement;

typedef struct Else Else;

/**
 * @brief Tag of Else.
 */
typedef enum {
    Else_Else_Statement, /**< A final `else` */
    Else_ElseIf,         /**< An `else if`, i.e. an `else` with an if inside */
} ElseTag;

/**
 * @brief An if statement with its condition, body and optional else branch.
 */
struct IfStatement {
    AstPart *condition;   /**< Heap allocated condition of the if */
    Ast body;             /**< Body executed when the condition is true */
    Else *else_statement; /**< The else branch, NULL if there is none */
};

/**
 * @brief The else branch of an if statement, either `else` or `else if`.
 */
struct Else {
    ElseTag tag; /**< Which member of the union is in use */
    union {
        /** A final `else` with its body */
        struct {
            Ast body;
        } Else_Statement;

        /** An `else if`, stored as the if statement it contains */
        IfStatement *ElseIf;
    };
};

/**
 * @brief Tag of AstPart.
 */
typedef enum {
    Function,   /**< A function definition */
    Import,     /**< An import */
    If,         /**< An if statement */
    While,      /**< A while loop */
    Statement,  /**< A statement */
    Arithmetic, /**< An expression, e.g. the condition of an if or a while, or
                   the right side of a statement */
    Return,     /**< A return statement */
} AstPartTag;

/**
 * @brief A part of the AST: a function, an import, an if, a while loop, etc.
 */
struct AstPart {
    AstPartTag tag; /**< Which member of the union is in use */
    union {
        /** A function with its signature and body */
        struct {
            FunctionSignature signature; /**< Signature of the function */
            Ast body;                    /**< Body of the function */
        } Function;

        /** An import of the module `name` */
        struct {
            char *name;
        } Import;

        /** An if statement */
        IfStatement If;

        /** A while loop with its condition and body */
        struct {
            AstPart *condition; /**< Heap allocated condition of the loop */
            Ast body;           /**< Body executed while the condition holds */
        } While;

        /** A statement, e.g. a variable definition, an assignment or a call */
        struct {
            StatementLeftSide *left_side; /**< Left side, or NULL */
            ArithmeticPart right_side;    /**< Right side, the expression */
        } Statement;

        /** An expression */
        ArithmeticPart Arithmetic;

        /** A return statement with the returned expression */
        struct {
            ArithmeticPart expression;
        } Return;
    };
};

/**
 * @brief Parses the whole source code from the scanner.
 *
 * The source code is expected to be exactly one import followed by any number
 * of function definitions until the end of the file. The import is only
 * checked to have a valid form, its name is not validated here.
 *
 * @param self The parser, the resulting AST is stored in its `ast` field
 * @return 0 on success, otherwise the code of the first error found:
 * LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR, REDEFINED_SEMANTICS or
 * INTERNAL_ERROR
 */
int parse(Parser *self);

/**
 * @brief Frees the parser and everything in it.
 *
 * This frees the AST recursively, the symtable and the peeked token, if any.
 *
 * @param self The parser to free
 */
void free_parser(Parser *self);

/**
 * @brief Pushes an AstPart into the main AST, i.e. an import or a function.
 *
 * @param self The parser whose AST is pushed into
 * @param astpart The part to push, owned by the AST on success
 * @return 0 on success, INTERNAL_ERROR if memory could not be allocated
 */
int ast_push(Parser *self, AstPart astpart);

/**
 * @brief Pushes an AstPart into an Ast.
 *
 * This is the same as ast_push(), but it works with any Ast, e.g. the body of
 * a function, an if or a while, whereas ast_push() is used solely for the main
 * AST.
 *
 * @param ast The Ast to push into
 * @param ast_part The part to push, owned by the Ast on success
 * @return 0 on success, INTERNAL_ERROR if memory could not be allocated
 */
int ast_vec_push(Ast *ast, AstPart ast_part);

/**
 * @brief Initializes the parser.
 *
 * It preallocates room for 8 AstParts, resets the state and creates the
 * symtable with the built-in functions.
 *
 * @param self The parser to initialize
 * @return 0 on success, INTERNAL_ERROR if memory could not be allocated
 */
int init_parser(Parser *self);

/**
 * @brief Returns the next token from the scanner.
 *
 * If a token was peeked, it is returned without advancing the scanner,
 * otherwise the scanner is advanced.
 *
 * @param self The parser
 * @param token The next token, owned by the caller who has to free it with
 * free_token()
 * @return 0 on success, LEXICAL_ANALYSIS_ERROR on a lexical error
 */
int next_token(Parser *self, Token *token);

/**
 * @brief Peeks the next token from the scanner without consuming it.
 *
 * The scanner is advanced and the token is kept as peeked, so the next call of
 * next_token() or peek_token() returns it again without advancing the scanner.
 *
 * @param self The parser
 * @param token Pointer to the peeked token, owned by the parser, so it must not
 * be freed and may only be used until the next call of next_token()
 * @return 0 on success, LEXICAL_ANALYSIS_ERROR on a lexical error
 */
int peek_token(Parser *self, Token **token);

/**
 * @brief Compares two operations by how strongly they bind.
 *
 * - Multiplication and division bind stronger than addition and subtraction,
 *   so `a * b + c` is `(a * b) + c`.
 * - Relational operators bind stronger than equality ones, equality binds
 *   stronger than `&&` and `&&` binds stronger than `||`, so `a && b || c` is
 *   `(a && b) || c`.
 * - Operations of the same kind are compared as equal.
 *
 * @param operation The operation to compare
 * @param other The operation to compare it with
 * @return 1 if `operation` binds weaker than `other`, 0 if both bind equally
 * and -1 if `operation` binds stronger than `other`
 */
int operation_compare(Operation operation, Operation other);

/**
 * @brief Converts a token into an Operation.
 *
 * @param token The token to convert
 * @param operation The resulting operation
 * @return 0 on success, SYNTACTIC_ANALYSIS_ERROR if the token is not an
 * operator
 */
int operation_from_token(const Token *token, Operation *operation);

/**
 * @brief Returns the numerical precedence of an operation.
 *
 * The lower the number, the stronger the operation binds. The values are based
 * on https://en.wikipedia.org/wiki/Order_of_operations#Programming_languages
 *
 * @param operation The operation
 * @return The precedence of the operation
 */
short precedence_from_operation(Operation operation);

/**
 * @brief Converts a token into a data type.
 *
 * The conversion is based on the keyword of the token. `Any` is not a keyword,
 * so it is recognized by the text of an identifier.
 *
 * @param token The token to convert
 * @param data_type The resulting data type
 * @return 0 on success, SYNTACTIC_ANALYSIS_ERROR if the token is not a data
 * type
 */
int data_type_from_token(const Token *token, DataType *data_type);

/**
 * @brief Pushes a parameter into the parameters of a function signature.
 *
 * @param self The parameters to push into
 * @param argument The parameter to push, owned by `self` on success
 * @return 0 on success, INTERNAL_ERROR if memory could not be allocated
 */
int function_signature_arguments_push(FunctionSignatureArguments *self,
                                      FunctionSignatureArgument argument);

/**
 * @brief Pushes an argument into the arguments of a function call.
 *
 * @param self The arguments to push into
 * @param argument The argument to push, owned by `self` on success
 * @return 0 on success, INTERNAL_ERROR if memory could not be allocated
 */
int function_call_arguments_push(FunctionCallArguments *self,
                                 FunctionCallArgument argument);

/**
 * @brief Frees all AstParts in an Ast and its array.
 *
 * @param ast The Ast to free, the struct itself is not freed
 */
void free_ast_vec(Ast *ast);

/**
 * @brief Frees the contents of an AstPart.
 *
 * Bodies of functions, ifs and whiles are freed recursively.
 *
 * @param ast_part The part to free, the struct itself is not freed
 */
void free_ast_part(AstPart *ast_part);

/**
 * @brief Frees the contents of an IfStatement, including its else branch.
 *
 * @param if_statement The if statement to free, the struct itself is not freed
 */
void free_if(IfStatement *if_statement);

/**
 * @brief Frees an Else branch, including the struct itself.
 *
 * @param else_statement The else branch to free
 */
void free_else(Else *else_statement);

/**
 * @brief Frees the contents of an ArithmeticPart.
 *
 * Both sides of an operation are freed recursively.
 *
 * @param arithmetic_part The expression to free, the struct itself is not
 * freed
 */
void free_arithmetic_part(ArithmeticPart *arithmetic_part);

/**
 * @brief Frees all parameters of a function signature and their array.
 *
 * @param arguments The parameters to free, the struct itself is not freed
 */
void free_function_signature_arguments(FunctionSignatureArguments *arguments);

/**
 * @brief Frees all arguments of a function call and their array.
 *
 * @param arguments The arguments to free, the struct itself is not freed
 */
void free_function_call_arguments(FunctionCallArguments *arguments);

/**
 * @brief Frees the left side of a statement, including the struct itself.
 *
 * This frees the name and the data type of a variable definition, or the name
 * of an identifier.
 *
 * @param left_side The left side to free
 */
void free_statement_left_side(StatementLeftSide *left_side);

/**
 * @brief Makes a deep copy of a function signature parameter.
 *
 * @param argument The parameter to copy
 * @param copy The copy, owned by the caller
 * @return 0 on success, INTERNAL_ERROR if memory could not be allocated
 */
int copy_function_signature_argument(FunctionSignatureArgument *argument,
                                     FunctionSignatureArgument *copy);

/**
 * @brief Makes a deep copy of all parameters of a function signature.
 *
 * @param arguments The parameters to copy
 * @param copy The copy, owned by the caller
 * @return 0 on success, INTERNAL_ERROR if memory could not be allocated
 */
int copy_function_signature_arguments(FunctionSignatureArguments *arguments,
                                      FunctionSignatureArguments *copy);

/**
 * @brief Frees the name and the parameters of a function signature.
 *
 * @param signature The signature to free, the struct itself is not freed
 */
void free_function_signature(FunctionSignature *signature);

/**
 * @brief Parses a function.
 *
 * The `def` keyword is already consumed. For the main function only `@main` is,
 * so the `def` is consumed here. This parses the following parts of the
 * function:
 * - name
 * - parameters, if any
 * - return type, if any
 * - body, which is either an expression on the same line or an indented block
 *
 * The signature is also inserted into the symtable.
 *
 * @param self The parser
 * @param is_main Non-zero if the function is `@main`
 * @param ast_part The parsed function, owned by the caller on success
 * @return 0 on success, otherwise the code of the first error found:
 * LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR, REDEFINED_SEMANTICS or
 * INTERNAL_ERROR
 */
int parse_function(Parser *self, int is_main, AstPart *ast_part);

/**
 * @brief Parses an import.
 *
 * Both of the following forms are accepted:
 * - `import module_name`, which imports the module, so it can be referred to
 *   as `module_name.something`
 * - `import module_name.*`, which imports everything from the module into the
 *   scope
 *
 * @param self The parser
 * @param ast_part The parsed import, owned by the caller on success
 * @return 0 on success, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR or
 * INTERNAL_ERROR on error
 */
int parse_import(Parser *self, AstPart *ast_part);

/**
 * @brief Parses an entire statement.
 *
 * This includes
 * - a definition or an assignment of a variable, if there is one
 * - the expression on the right side
 *
 * @param self The parser
 * @param statement_beginning What the statement begins with, which is already
 * consumed
 * @param ast_part The parsed statement, owned by the caller on success
 * @return 0 on success, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR or
 * INTERNAL_ERROR on error
 */
int parse_statement(Parser *self, StatementBeginning statement_beginning,
                    AstPart *ast_part);

/**
 * @brief Parses a body of a function, an if, an else or a while loop.
 *
 * Lines are parsed until the indentation drops to `closing_indent`, which is
 * the indentation of the line that opened the body.
 *
 * @param self The parser
 * @param closing_indent Indentation level that ends the body
 * @param body The parsed body, empty if the body has no lines. On success it
 * is owned by the caller, on error it is already freed.
 * @return 0 on success, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR or
 * INTERNAL_ERROR on error
 */
int parse_body(Parser *self, short closing_indent, Ast *body);

/**
 * @brief Parses a while loop.
 *
 * The `while` keyword is already consumed. This parses the condition up to the
 * `do` keyword and the body.
 *
 * @param self The parser
 * @param ast_part The parsed loop, owned by the caller on success
 * @return 0 on success, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR or
 * INTERNAL_ERROR on error
 */
int parse_while(Parser *self, AstPart *ast_part);

/**
 * @brief Parses an if statement.
 *
 * The `if` keyword is already consumed. This parses the condition up to the
 * `then` keyword, the body and the else branch, if there is one. The `else`
 * has to have the same indentation as the `if`.
 *
 * @param self The parser
 * @param if_statement The parsed if statement, owned by the caller on success
 * @return 0 on success, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR or
 * INTERNAL_ERROR on error
 */
int parse_if(Parser *self, IfStatement *if_statement);

/**
 * @brief Parses an expression, like `(1 + 3) * ((1 - 3) / (3 + 5)) * 10`, into
 * a single nested ArithmeticPart.
 *
 * Operators with a precedence number greater than or equal to `precedence` are
 * not part of the expression, they are left for the caller.
 *
 * @param self The parser
 * @param precalculated_left_side Name of an identifier that is already
 * consumed and starts the expression, or NULL if the expression starts with
 * the next token
 * @param precedence Precedence of the operation whose right side is parsed, or
 * OPEN_PAREN_PRECEDENCE for a whole expression
 * @param breaking_token_condition Returns non-zero for a token that ends the
 * expression
 * @param arithmetic_part The parsed expression, owned by the caller on success
 * @return 0 on success, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR or
 * INTERNAL_ERROR on error
 */
int parse_arithmetics(Parser *self, char *precalculated_left_side,
                      short precedence,
                      int (*breaking_token_condition)(Token *),
                      ArithmeticPart *arithmetic_part);

/**
 * @brief Expects the next token to have a given type.
 *
 * @param self The parser
 * @param type The expected type of the token
 * @param token The consumed token, owned by the caller on success
 * @return 0 if the token has the type, LEXICAL_ANALYSIS_ERROR on a lexical
 * error, SYNTACTIC_ANALYSIS_ERROR if it has another type, in which case the
 * token is already freed
 */
int expect_token(Parser *self, tType type, Token *token);

/**
 * @brief Expects the next token to be a given keyword.
 *
 * This is the same as expect_token(), but for a keyword.
 *
 * @param self The parser
 * @param keyword The expected keyword
 * @param token The consumed token, owned by the caller on success
 * @return 0 if the token is the keyword, LEXICAL_ANALYSIS_ERROR on a lexical
 * error, SYNTACTIC_ANALYSIS_ERROR if it is another token, in which case the
 * token is already freed
 */
int expect_keyword(Parser *self, tKeyword keyword, Token *token);

/**
 * @brief Reads an explicit data type, i.e. a colon followed by a data type.
 *
 * If the next token is not a colon, no data type is expected and nothing is
 * consumed.
 *
 * @param self The parser
 * @param data_type The data type, owned by the caller who has to free it, or
 * NULL if there is no explicit data type
 * @return 0 on success, LEXICAL_ANALYSIS_ERROR, SYNTACTIC_ANALYSIS_ERROR or
 * INTERNAL_ERROR on error
 */
int read_data_type(Parser *self, DataType **data_type);

/**
 * @brief Converts a token into a DataTypeWithValue.
 *
 * An opening parenthesis is converted into the unit and consumes the closing
 * one.
 *
 * @param self The parser
 * @param token The token to convert
 * @param data_type The resulting data type, which has to be freed with
 * free_data_type_with_value()
 * @return 0 on success, SYNTACTIC_ANALYSIS_ERROR if the token cannot be
 * converted, INTERNAL_ERROR if memory could not be allocated
 */
int data_type_with_value_from_token(Parser *self, const Token *token,
                                    DataTypeWithValue *data_type);

/**
 * @brief Frees the value of a DataTypeWithValue.
 *
 * Only a string value is heap allocated, everything else is not freed.
 *
 * @param data_type The data type to free, the struct itself is not freed
 */
void free_data_type_with_value(DataTypeWithValue *data_type);

/**
 * @brief Creates a VariableDataType with an unknown value from a DataType.
 *
 * @param data_type The data type, or NULL
 * @param variable_data_type The result, owned by the caller, NULL if
 * `data_type` is NULL
 * @return 0 on success, INTERNAL_ERROR if memory could not be allocated
 */
int create_unknown_variable_data_type(DataType *data_type,
                                      VariableDataType **variable_data_type);

/**
 * @brief Frees a VariableDataType, including its value if it is known.
 *
 * @param variable_data_type The data type to free, the struct itself is freed
 */
void free_variable_data_type(VariableDataType *variable_data_type);

/**
 * @brief Converts a token into an ArithmeticPart.
 *
 * @param token The token to convert
 * @param arithmetic_part The resulting expression, owned by the caller on
 * success
 * @return 0 on success, SYNTACTIC_ANALYSIS_ERROR if the token cannot be
 * converted, INTERNAL_ERROR if memory could not be allocated
 */
int arithmetic_part_from_token(Token *token, ArithmeticPart *arithmetic_part);

#endif
