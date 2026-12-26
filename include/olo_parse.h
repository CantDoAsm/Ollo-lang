#ifndef OLO_PARSE_H
#define OLO_PARSE_H
#include "common.h"
#include "olo_lexer.h"
#include "olo_value.h"
// Ollo language parser
// as per the parser, i will use a pratt parser, it is popular and 'just works'
// an expression such as '(2 + 2) - (9 x 2) / 5' will be represented in memory
// as
/*
        -
        |
       / \
      /   \
    +       ÷
    |       |
   / \     / \
  2   2   x   5
          |
         / \
        9   2

*/
typedef enum {
  ND_BINARY,
  ND_UNARY,
  ND_INT,
  ND_FLOAT,
  ND_BOOL,
  ND_SV, // string view
  ND_CAST,
  ND_VAR_DECL,
  ND_ASSIGN,
  ND_VARIABLE,
  ND_BLOCK, // scopes
  ND_IF,
  ND_WHILE, //loops
  ND_FN_DECL, // seperate from a function call
  ND_PARAM, // function parameter(s) param1 -> param2 -> ... -> NULL
  ND_FN_CALL,
  ND_STRUCT_DEF,
  ND_STRUCT_LIT,
  ND_FIELD_INIT,
  ND_MEMBER,
  ND_PROGRAM,
  ND_PRINT,
  ND_RETURN,
} NodeKind;
typedef struct Node Node;

struct Node {
  NodeKind kind;
  Token token; // Tokens store numeric values associated with them
  TokenType declared_type;
  Token type_token;
  ValueType resolved_type;
  Node *lhs;
  Node *rhs;
  Node *params;
  Node *next;
  Node *else_branch;
  Node *resolved_structure;
};
typedef Node *NodePtr;
GEN_DA_HEAD(NodePtr, NodeList)

typedef struct {
  Token name;
  int depth;
} olo_Local;

typedef struct {
  olo_Lexer lexer;       // stores the current line number as well
  olo_Local locals[255]; // every part needs symbol tracking, huh...
  int local_count;
  int scope_depth;
  Token current;
  Node *head; // head of the AST
  bool had_error;
} olo_Parser;
bool init_parser(olo_Parser *parser, const char *source);
void deinit_parser(olo_Parser *parser);
Node *make_node(NodeKind kind, Token token);
Node *make_binary_node(Token op, Node *lhs, Node *rhs);
bool parse_ast(olo_Parser *parser);
#endif
