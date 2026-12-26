#ifndef OLO_LEXER_H
#define OLO_LEXER_H
#include "common.h"
#include "olo_da.h"
#include "stdbool.h"
#include <stdio.h>
// ollo language syntax:
// ollo will be fairly C-based with some alterations
// builtin print function:
// <print> (<literal/variable>, <literal/variable>, ...)
// print the given value list between the paranthesis to the stdout
// variable declaration:
// <ident>: <type> = <literal>
// scopes:
// {<code>}
// control flow:
// if <expression> <scope>
// execute <scope> if expression evaluates to true
// (after if statement) else  <scope>
// execute <scope> if previous if-statement expression is false
// while <expression> <scope>
// execute <scope> and check <expression> to either exit if it is false or
// continue repeating if true. functions: fn <ident>(<ident>: <type>, <ident>:
// <type> ...) -> <type> <scope> list the parameters in the parenthesis with
// <ident>: <type> pairs then use the arrow operator to point to the return
// type (only one value). The return type can be omitted for functions that
// return no value; use `return` for no value or `return <expression>` otherwise.
typedef enum {
  TK_INT_LIT,
  TK_ADD,
  TK_SUB,
  TK_MULT,
  TK_DIV,
  TK_STR_LIT,
  TK_TRUE,
  TK_FALSE,
  TK_NIL,
  TK_EQ,
  TK_EQ_EQ,
  TK_NEQ,
  TK_LESS,
  TK_HIGHER,
  TK_LESS_EQ,
  TK_HIGHER_EQ,
  TK_NOT,
  TK_LPAREN,
  TK_RPAREN,
  TK_LBRACE,
  TK_RBRACE,
  TK_COMMA,
  TK_COLON,
  TK_DOT,
  TK_ARROW,
  TK_PRINT,
  TK_DEC_LIT,

  TK_AND,
  TK_OR,
  TK_IF,
  TK_ELSE,
  TK_WHILE,
  TK_FN,
  TK_INT,
  TK_FLOAT,
  TK_STR,
  TK_SV,
  TK_BOOL,
  TK_RETURN,
  TK_STRUCT,

  TK_IDENTIFIER,
  TK_EOF,
  TK_INVALID,
  TK_NEWLINE,
} TokenType;
typedef struct {
  TokenType type;
  union value {
    double decimal;
    olo_i64 integer;
    char *string; // heap allocated
  } value;
  size_t line;
} Token;

GEN_DA_HEAD(Token, Tokens)

typedef struct {
  Tokens tokens;
  int current_char;
  FILE *fp;
  const char *source_path;
  size_t line;
} olo_Lexer;
bool init_lexer_state(olo_Lexer *ls, const char *path);
void deinit_lexer_state(olo_Lexer *ls);
Token next_token(olo_Lexer *ls);
#endif
