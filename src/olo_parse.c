#include "olo_parse.h"
#include "olo_error.h"
#include "olo_lexer.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
GEN_DA_IMPL(NodePtr, NodeList)
// TODO: semantically analyse structs, struct member access and struct literals
static void parse_advance(olo_Parser *parser) {
  parser->current = next_token(&parser->lexer);
}

static Token peek(const olo_Parser *parser) { return parser->current; }

static bool match(olo_Parser *parser, TokenType type) {
  if (peek(parser).type != type) {
    return false;
  }

  parse_advance(parser);
  return true;
}

static void parse_error(olo_Parser *parser, const char *fmt, ...) {
  parser->had_error = true;
  va_list args;
  va_start(args, fmt);
  olo_vreport_error(parser->lexer.source_path, parser->current.line, fmt, args);
  va_end(args);
}

static bool consume(olo_Parser *parser, TokenType type) {
  if (match(parser, type)) {
    return true;
  }

  parse_error(parser, "expected token %d, got %d instead\n", type,
              peek(parser).type);
  return false;
}

bool init_parser(olo_Parser *parser, const char *source) {
  if (!init_lexer_state(&parser->lexer, source)) {
    return false;
  }
  parser->scope_depth = 0;
  parser->local_count = 0;
  parser->head = NULL;
  parser->had_error = false;
  parse_advance(parser);
  return true;
}
static void free_node(Node *node) {
  if (!node) {
    return;
  }
  free_node(node->lhs);
  free_node(node->rhs);
  free_node(node->params);
  free_node(node->next);
  free_node(node->else_branch);
  free(node);
}

void deinit_parser(olo_Parser *parser) {
  free_node(parser->head);
  parser->head = NULL;
  deinit_lexer_state(&parser->lexer);
}
static olo_i32 precedence_for(TokenType type) {
  switch (type) {
  case TK_OR:
    return 1;
  case TK_AND:
    return 2;
  case TK_EQ_EQ:
  case TK_NEQ:
    return 3;
  case TK_LESS:
  case TK_HIGHER:
  case TK_LESS_EQ:
  case TK_HIGHER_EQ:
    return 4;
  case TK_ADD:
  case TK_SUB:
    return 10;

  case TK_MULT:
  case TK_DIV:
    return 20;

  default:
    return 0;
  }
}
Node *make_node(NodeKind kind, Token token) {
  Node *node = calloc(1, sizeof(*node));
  if (!node) {
    return NULL;
  }
  node->kind = kind;
  node->token = token;
  return node;
}
Node *make_binary_node(Token op, Node *lhs, Node *rhs) {
  Node *node = make_node(ND_BINARY, op);
  if (!node) {
    return NULL;
  }
  node->lhs = lhs;
  node->rhs = rhs;
  return node;
}
static bool is_valid_type(TokenType value_type) {
  bool is_primitive = value_type == TK_BOOL || value_type == TK_INT ||
                      value_type == TK_FLOAT || value_type == TK_SV;
  if (value_type == TK_IDENTIFIER || is_primitive) {
    return true;
  }
  return false;
}
static Node *parse_expression(olo_Parser *parser, olo_i32 minimum_precedence);
static Node *parse_expression_rest(olo_Parser *parser, Node *left,
                                   olo_i32 minimum_precedence);
static Node *parse_fn_call(olo_Parser *parser, Token name);
static Node *parse_struct_literal(olo_Parser *parser, Token brace);
static Node *parse_prefix(olo_Parser *parser) {
  Token token = peek(parser);
  if (match(parser, TK_TRUE) || match(parser, TK_FALSE)) {
    return make_node(ND_BOOL, token);
  }
  if (match(parser, TK_NOT)) {
    Node *operand = parse_expression(parser, 5);
    if (!operand) {
      return NULL;
    }
    Node *node = make_node(ND_UNARY, token);
    if (!node) {
      free(operand);
      return NULL;
    }
    node->lhs = operand;
    return node;
  }
  if (match(parser, TK_INT_LIT)) {
    return make_node(ND_INT, token);
  }
  if (match(parser, TK_DEC_LIT)) {
    return make_node(ND_FLOAT, token);
  }
  if (match(parser, TK_STR_LIT)) {
    return make_node(ND_SV,
                     token); // TODO: every string is a string view for now
  }
  if (match(parser, TK_LBRACE)) {
    return parse_struct_literal(parser, token);
  }
  if (match(parser, TK_IDENTIFIER)) {
    if (peek(parser).type == TK_LPAREN) {
      return parse_fn_call(parser, token);
    }
    return make_node(ND_VARIABLE, token);
  }
  if (token.type == TK_INT || token.type == TK_FLOAT || token.type == TK_SV) {
    parse_advance(parser);
    if (!consume(parser, TK_LPAREN)) {
      return NULL;
    }
    Node *expression = parse_expression(parser, 0);
    if (!expression || !consume(parser, TK_RPAREN)) {
      free(expression);
      return NULL;
    }
    Node *cast = make_node(ND_CAST, token);
    if (!cast) {
      free(expression);
      return NULL;
    }
    cast->declared_type = token.type;
    cast->lhs = expression;
    return cast;
  }
  if (match(parser, TK_LPAREN)) {
    Node *expression = parse_expression(parser, 0);
    if (!expression) {
      return NULL;
    }
    if (!consume(parser, TK_RPAREN)) {
      free(expression);
      return NULL;
    }

    return expression;
  }
  return NULL;
}
static Node *parse_block(olo_Parser *parser);
static Node *parse_typed_identifier(olo_Parser *parser, NodeKind kind) {
  if (peek(parser).type != TK_IDENTIFIER) {
    parse_error(parser, "expected identifier\n");
    return NULL;
  }

  Token name = peek(parser);
  parse_advance(parser);

  if (!consume(parser, TK_COLON)) {
    return NULL;
  }

  TokenType declared_type = peek(parser).type;
  if (!is_valid_type(declared_type)) {
    parse_error(parser, "expected type");
    return NULL;
  }
  Token type_token = peek(parser);
  parse_advance(parser);

  Node *typed_identifier = make_node(kind, name);
  if (!typed_identifier) {
    return NULL;
  }
  typed_identifier->declared_type = declared_type;
  typed_identifier->type_token = type_token;
  return typed_identifier;
}
static Node *parse_fn_decl(olo_Parser *parser) {
  Node *fn_node = make_node(ND_FN_DECL, peek(parser));
  if (!fn_node) {
    return NULL;
  }
  parse_advance(parser);
  // Parse the function identifier.
  if (peek(parser).type != TK_IDENTIFIER) {
    parse_error(parser, "expected function name after 'fn'");
    goto err;
  }
  fn_node->lhs = make_node(ND_VARIABLE, peek(parser));
  if (!fn_node->lhs) {
    goto err;
  }
  parse_advance(parser);
  if (!consume(parser, TK_LPAREN)) {
    goto err;
  }
  // Parameters are separate from fn_node->next, which links statements.
  Node **next_param = &fn_node->params;
  while (peek(parser).type != TK_RPAREN) {
    Node *param = parse_typed_identifier(parser, ND_PARAM);
    if (!param) {
      goto err;
    }
    *next_param = param;
    next_param = &param->next;

    if (!match(parser, TK_COMMA)) {
      break;
    }
    if (peek(parser).type == TK_RPAREN) {
      parse_error(parser, "expected parameter after ','");
      goto err;
    }
  }
  if (!consume(parser, TK_RPAREN)) {
    goto err;
  }

  if (match(parser, TK_ARROW)) {
    TokenType return_type = peek(parser).type;
    if (!is_valid_type(return_type)) {
      parse_error(parser, "expected function return type");
      goto err;
    }
    fn_node->declared_type = return_type;
    parse_advance(parser);
  } else {
    fn_node->declared_type = TK_NIL;
  }

  if (!consume(parser, TK_LBRACE)) {
    goto err;
  }

  // parse the function body
  fn_node->rhs = parse_block(parser);
  if (!fn_node->rhs) {
    goto err;
  }
  return fn_node;
err: {
    free_node(fn_node);
    return NULL;
  }
}
static Node *parse_statement(olo_Parser *parser);
static Node *parse_block(olo_Parser *parser) {
  parser->scope_depth++;
  Node *block = make_node(ND_BLOCK, peek(parser));
  if (!block) {
    parser->scope_depth--;
    return NULL;
  }
  Node **next_statement = &block->lhs;
  while (peek(parser).type == TK_NEWLINE) {
    parse_advance(parser);
  }
  while (peek(parser).type != TK_RBRACE && peek(parser).type != TK_EOF) {
    Node *statement = parse_statement(parser);
    if (!statement) {
      free_node(block);
      parser->scope_depth--;
      return NULL;
    }
    *next_statement = statement;
    next_statement = &statement->next;
    if (peek(parser).type == TK_NEWLINE) {
      do {
        parse_advance(parser);
      } while (peek(parser).type == TK_NEWLINE);
    } else if (peek(parser).type != TK_EOF) {
      parse_error(parser, "expected a newline between statements\n");
      free_node(block);
      parser->scope_depth--;
      return NULL;
    }
  }
  if (!consume(parser, TK_RBRACE)) {
    free_node(block);
    parser->scope_depth--;
    return NULL;
  }
  parser->scope_depth--;
  return block;
}
static Node *parse_print(olo_Parser *parser) {
  Token print_token = peek(parser);

  if (!consume(parser, TK_PRINT) || !consume(parser, TK_LPAREN)) {
    return NULL;
  }

  Node *print_node = make_node(ND_PRINT, print_token);
  if (!print_node) {
    return NULL;
  }

  Node **next_argument = &print_node->lhs;

  if (peek(parser).type != TK_RPAREN) {
    do {
      Node *expr = parse_expression(parser, 0);
      if (!expr) {
        free_node(print_node);
        return NULL;
      }

      *next_argument = expr;
      next_argument = &expr->next;
    } while (match(parser, TK_COMMA));
  }

  if (!consume(parser, TK_RPAREN)) {
    free_node(print_node);
    return NULL;
  }
  return print_node;
}

static Node *parse_var_decl(olo_Parser *parser, Token name) {
  if (!consume(parser, TK_COLON)) {
    return NULL;
  }

  TokenType declared_type = peek(parser).type;
  if (!is_valid_type(declared_type)) {
    parse_error(parser, "expected type");
    return NULL;
  }
  Token type_token = peek(parser);
  parse_advance(parser);
  if (!consume(parser, TK_EQ)) {
    return NULL;
  }

  Node *initializer = parse_expression(parser, 0);
  if (!initializer) {
    return NULL;
  }

  Node *declaration = make_node(ND_VAR_DECL, name);
  if (!declaration) {
    free_node(initializer);
    return NULL;
  }
  declaration->declared_type = declared_type;
  declaration->type_token = type_token;
  declaration->lhs = initializer;
  return declaration;
}

static Node *parse_struct_literal(olo_Parser *parser, Token brace) {
  Node *literal = make_node(ND_STRUCT_LIT, brace);
  if (!literal) {
    return NULL;
  }

  Node **next_field = &literal->params;
  while (peek(parser).type != TK_RBRACE) {
    if (peek(parser).type != TK_IDENTIFIER) {
      parse_error(parser, "expected struct literal field name");
      goto err;
    }

    Token field_name = peek(parser);
    parse_advance(parser);
    if (!consume(parser, TK_EQ)) {
      goto err;
    }

    Node *value = parse_expression(parser, 0);
    if (!value) {
      if (!parser->had_error) {
        parse_error(parser, "expected struct literal field value");
      }
      goto err;
    }

    Node *field = make_node(ND_FIELD_INIT, field_name);
    if (!field) {
      free_node(value);
      goto err;
    }
    field->lhs = value;
    *next_field = field;
    next_field = &field->next;

    if (!match(parser, TK_COMMA)) {
      break;
    }
    if (peek(parser).type == TK_RBRACE) {
      parse_error(parser, "expected field after ','");
      goto err;
    }
  }

  if (!consume(parser, TK_RBRACE)) {
    goto err;
  }
  return literal;

err:
  free_node(literal);
  return NULL;
}

static Node *parse_fn_call(olo_Parser *parser, Token name){
  Node *call_node = make_node(ND_FN_CALL, name);
  if (!call_node) {
    return NULL;
  }
  if (!consume(parser, TK_LPAREN)){
    goto err;
  }
  Node **next_argument = &call_node->lhs;
  if(peek(parser).type != TK_RPAREN){
    for (;;){
      Node *argument = parse_expression(parser, 0);
      if(!argument){
        goto err;
      }
      *next_argument = argument;
      next_argument = &argument->next;
      if(!match(parser, TK_COMMA)){
        break;
      }
      if(peek(parser).type == TK_RPAREN){
        parse_error(parser, "expected argument after ','");
        goto err;
      }
    }
  }
  if (!consume(parser, TK_RPAREN)){
    goto err;
  }
  return call_node;
err: {
  free_node(call_node);
  return NULL;
}
}

static Node *parse_ident(olo_Parser *parser) {
  Token name = peek(parser);
  match(parser, TK_IDENTIFIER);

  if (peek(parser).type == TK_COLON) {
    return parse_var_decl(parser, name);
  }
  if (peek(parser).type == TK_LPAREN) {
    Node *call = parse_fn_call(parser, name);
    if (!call) {
      return NULL;
    }
    return parse_expression_rest(parser, call, 0);
  }

  Node *target = make_node(ND_VARIABLE, name);
  if (!target) {
    return NULL;
  }
  target = parse_expression_rest(parser, target, 0);
  if (!target) {
    return NULL;
  }

  if (match(parser, TK_EQ)) {
    Node *value = parse_expression(parser, 0);
    if (!value) {
      free_node(target);
      return NULL;
    }
    Node *assignment = make_node(ND_ASSIGN, name);
    if (!assignment) {
      free_node(target);
      free_node(value);
      return NULL;
    }
    assignment->lhs = value;
    assignment->rhs = target;
    return assignment;
  }

  return target;
}

static Node *parse_if_statement(olo_Parser *parser) {
  Node *if_node = make_node(ND_IF, peek(parser));
  if (!if_node) {
    return NULL;
  }
  parse_advance(parser);
  if_node->rhs = parse_expression(parser, 0);
  if (!if_node->rhs) {
    goto err;
  }
  if (peek(parser).type != TK_LBRACE) {
    parse_error(parser, "expected '{' after if condition\n");
    goto err;
  }
  if (!consume(parser, TK_LBRACE)) {
    goto err;
  }
  if_node->lhs = parse_block(parser);
  if (!if_node->lhs) {
    goto err;
  }

  if (match(parser, TK_ELSE)) {
    if (!consume(parser, TK_LBRACE)) {
      goto err;
    }
    if_node->else_branch = parse_block(parser);
    if (!if_node->else_branch) {
      goto err;
    }
  }
  return if_node;
err: {
    free_node(if_node);
    return NULL;
  }
}
static Node *parse_while_loop(olo_Parser *parser) {
  Node *while_node = make_node(ND_WHILE, peek(parser));
  if (!while_node) {
    return NULL;
  }
  parse_advance(parser);
  while_node->rhs = parse_expression(parser, 0);
  if (!while_node->rhs) {
    goto err;
  }
  if (peek(parser).type != TK_LBRACE) {
    parse_error(parser, "expected '{' after loop condition\n");
    goto err;
  }
  if (!consume(parser, TK_LBRACE)) {
    goto err;
  }
  while_node->lhs = parse_block(parser);
  if (!while_node->lhs) {
    goto err;
  }
  return while_node;
err:
  {
    free_node(while_node);
    return NULL;
  }
}
static Node *parse_return(olo_Parser *parser) {
  Token return_token = peek(parser);
  Node *return_node = make_node(ND_RETURN, return_token);
  if (!return_node) {
    return NULL;
  }
  parse_advance(parser);
  if (peek(parser).type != TK_NEWLINE && peek(parser).type != TK_RBRACE &&
      peek(parser).type != TK_EOF) {
    return_node->lhs = parse_expression(parser, 0);
    if (!return_node->lhs) {
      free_node(return_node);
      return NULL;
    }
  }
  return return_node;
}

static void skip_newlines(olo_Parser *parser) {
  while (peek(parser).type == TK_NEWLINE) {
    parse_advance(parser);
  }
}

static Node *parse_struct_def(olo_Parser *parser) {
  Node *struct_node = make_node(ND_STRUCT_DEF, peek(parser));
  if (!struct_node) {
    return NULL;
  }
  parse_advance(parser);
  if (peek(parser).type != TK_IDENTIFIER) {
    parse_error(parser, "expected struct name");
    goto err;
  }
  struct_node->rhs = make_node(ND_VARIABLE, peek(parser));
  if (!struct_node->rhs) {
    goto err;
  }
  parse_advance(parser);
  if (!consume(parser, TK_LBRACE)) {
    goto err;
  }
  skip_newlines(parser);

  Node **next_field = &struct_node->params;
  while (peek(parser).type != TK_RBRACE) {
    Node *field = parse_typed_identifier(parser, ND_PARAM);
    if (!field) {
      goto err;
    }
    *next_field = field;
    next_field = &field->next;

    skip_newlines(parser);
    if (!match(parser, TK_COMMA)) {
      break;
    }
    skip_newlines(parser);
    if (peek(parser).type == TK_RBRACE) {
      parse_error(parser, "expected field after ','");
      goto err;
    }
  }
  if (!consume(parser, TK_RBRACE)) {
    goto err;
  }
  return struct_node;
err:
  free_node(struct_node);
  return NULL;
}

static Node *parse_statement(olo_Parser *parser) {
  TokenType statement_type = peek(parser).type;
  switch (statement_type) {
  case TK_IDENTIFIER:
    return parse_ident(parser);
  case TK_PRINT:
    return parse_print(parser);
  case TK_LBRACE:
    if (!consume(parser, TK_LBRACE)) {
      return NULL;
    }
    return parse_block(parser);
  case TK_IF:
    return parse_if_statement(parser);
  case TK_WHILE:
    return parse_while_loop(parser);
  case TK_FN:
    return parse_fn_decl(parser);
  case TK_RETURN:
    return parse_return(parser);
  case TK_STRUCT:
    return parse_struct_def(parser);
  default:
    return parse_expression(parser, 0);
  }
}
static Node *parse_expression(olo_Parser *parser, olo_i32 minimum_precedence) {
  Node *left = parse_prefix(parser);
  if (!left) {
    return NULL;
  }
  return parse_expression_rest(parser, left, minimum_precedence);
}

static Node *parse_expression_rest(olo_Parser *parser, Node *left,
                                   olo_i32 minimum_precedence) {
  while (left) {
    Token operator = peek(parser);
    if (operator.type == TK_DOT) {
      parse_advance(parser);
      if (peek(parser).type != TK_IDENTIFIER) {
        parse_error(parser, "expected member name after '.'");
        free_node(left);
        return NULL;
      }

      Token member_name = peek(parser);
      parse_advance(parser);
      Node *member = make_node(ND_MEMBER, member_name);
      if (!member) {
        free_node(left);
        return NULL;
      }
      member->lhs = left;
      left = member;
      continue;
    }

    olo_i32 precedence = precedence_for(operator.type);
    if (precedence == 0 || precedence < minimum_precedence) {
      break;
    }
    if (!consume(parser, operator.type)) {
      return NULL;
    }
    Node *right = parse_expression(parser, precedence + 1);
    if (!right) {
      return NULL;
    }
    left = make_binary_node(operator, left, right);
  }
  return left;
}

bool parse_ast(olo_Parser *parser) {
  free_node(parser->head);
  parser->head = NULL;
  parser->had_error = false;
  Node *program = make_node(ND_PROGRAM, (Token){.type = TK_EOF});
  if (!program) {
    return false;
  }

  Node **next_statement = &program->lhs;
  while (parser->current.type != TK_EOF) {
    while (parser->current.type == TK_NEWLINE) {
      parse_advance(parser);
    }
    if (parser->current.type == TK_EOF) {
      break;
    }

    Node *statement = parse_statement(parser);
    if (!statement) {
      if (!parser->had_error) {
        parse_error(parser, "expected a statement\n");
      }
      free_node(program);
      return false;
    }
    *next_statement = statement;
    next_statement = &statement->next;

    if (parser->current.type != TK_NEWLINE && parser->current.type != TK_EOF) {
      parse_error(parser, "expected a newline between statements\n");
      free_node(program);
      return false;
    }
  }

  parser->head = program;
  return true;
}
