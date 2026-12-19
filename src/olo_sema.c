#include "olo_sema.h"
#include "olo_error.h"
#include "olo_ht.h"
#include "olo_value.h"
#include <stdio.h>
#include <stdarg.h>
typedef struct {
  ValueType type;
} SemaSymbol;
GEN_HT(SemaSymbol, SemaSymbolEntry, SemaSymbolTable)

typedef struct SemaScope SemaScope;
struct SemaScope {
  SemaSymbolTable symbols;
  SemaScope *parent;
};

static void sema_error(const char *source_path, size_t line,
                       const char *format, ...) {
  va_list args;
  va_start(args, format);
  olo_vreport_error(source_path, line, format, args);
  va_end(args);
}

static bool is_numeric(ValueType type) {
  return type == VT_INT || type == VT_DEC;
}

static ValueType token_type_to_value_type(TokenType type) {
  switch (type) {
  case TK_INT:
    return VT_INT;
  case TK_FLOAT:
    return VT_DEC;
  case TK_SV:
    return VT_SV;
  case TK_BOOL:
    return VT_BOOLEAN;
  default:
    return VT_INVALID;
  }
}

static bool scope_get(SemaScope *scope, const char *name, SemaSymbol *symbol) {
  for (; scope; scope = scope->parent) {
    if (SemaSymbol_table_get(&scope->symbols, name, symbol)) {
      return true;
    }
  }
  return false;
}

static bool analyze_expression(Node *node, SemaScope *scope,
                               const char *source_path) {
  if (!node) {
    return false;
  }

  switch (node->kind) {
  case ND_INT:
    node->resolved_type = VT_INT;
    return true;
  case ND_FLOAT:
    node->resolved_type = VT_DEC;
    return true;
  case ND_BOOL:
    node->resolved_type = VT_BOOLEAN;
    return true;
  case ND_SV:
    node->resolved_type = VT_SV;
    return true;
  case ND_VARIABLE: {
    SemaSymbol symbol;
    if (!scope_get(scope, node->token.value.string, &symbol)) {
      sema_error(source_path, node->token.line, "undefined variable '%s'\n",
                 node->token.value.string);
      return false;
    }
    node->resolved_type = symbol.type;
    return true;
  }
  case ND_CAST: {
    ValueType target_type = token_type_to_value_type(node->declared_type);
    if (target_type == VT_INVALID || target_type == VT_SV) {
      sema_error(source_path, node->token.line,
                 "cast requires a numeric value and numeric type\n");
      return false;
    }
    if (!analyze_expression(node->lhs, scope, source_path)) {
      return false;
    }
    if (!is_numeric(node->lhs->resolved_type)) {
      sema_error(source_path, node->token.line,
                 "cast requires a numeric value and numeric type\n");
      return false;
    }
    node->resolved_type = target_type;
    return true;
  }
  case ND_UNARY:
    if (!analyze_expression(node->lhs, scope, source_path)) {
      return false;
    }
    if (node->token.type != TK_NOT ||
        node->lhs->resolved_type != VT_BOOLEAN) {
      sema_error(source_path, node->token.line,
                 "logical not requires a boolean operand\n");
      return false;
    }
    node->resolved_type = VT_BOOLEAN;
    return true;
  case ND_BINARY: {
    if (!analyze_expression(node->lhs, scope, source_path) ||
        !analyze_expression(node->rhs, scope, source_path)) {
      return false;
    }
    TokenType op = node->token.type;
    if (op == TK_AND || op == TK_OR) {
      if (node->lhs->resolved_type != VT_BOOLEAN ||
          node->rhs->resolved_type != VT_BOOLEAN) {
        sema_error(source_path, node->token.line,
                   "logical operands must both be boolean\n");
        return false;
      }
      node->resolved_type = VT_BOOLEAN;
      return true;
    }
    if (op == TK_EQ_EQ || op == TK_NEQ) {
      if (node->lhs->resolved_type != node->rhs->resolved_type ||
          (!is_numeric(node->lhs->resolved_type) &&
           node->lhs->resolved_type != VT_BOOLEAN)) {
        sema_error(source_path, node->token.line,
                   "equality operands must have the same numeric or "
                   "boolean type\n");
        return false;
      }
      node->resolved_type = VT_BOOLEAN;
      return true;
    }
    if (op == TK_LESS || op == TK_HIGHER || op == TK_LESS_EQ ||
        op == TK_HIGHER_EQ) {
      if (!is_numeric(node->lhs->resolved_type) ||
          node->lhs->resolved_type != node->rhs->resolved_type) {
        sema_error(source_path, node->token.line,
                   "comparison operands must have the same numeric type\n");
        return false;
      }
      node->resolved_type = VT_BOOLEAN;
      return true;
    }
    if (!is_numeric(node->lhs->resolved_type) ||
        node->lhs->resolved_type != node->rhs->resolved_type) {
      sema_error(source_path, node->token.line,
                 "arithmetic operands must have the same numeric type; "
                 "use an explicit cast\n");
      return false;
    }
    node->resolved_type = node->lhs->resolved_type;
    return true;
  }
  default:
    sema_error(source_path, node->token.line,
               "expected an expression during semantic analysis\n");
    return false;
  }
}

static bool analyze_statement(Node *node, SemaScope *scope,
                              const char *source_path) {
  switch (node->kind) {
  case ND_VAR_DECL: {
    ValueType declared_type = token_type_to_value_type(node->declared_type);
    if (declared_type == VT_INVALID) {
      sema_error(source_path, node->token.line, "unsupported declared type\n");
      return false;
    }
    if (!analyze_expression(node->lhs, scope, source_path)) {
      return false;
    }
    if (node->lhs->resolved_type != declared_type) {
      sema_error(source_path, node->token.line,
                 "initializer type does not match declared type for '%s'; "
                 "use an explicit cast\n",
                 node->token.value.string);
      return false;
    }
    SemaSymbol existing;
    if (SemaSymbol_table_get(&scope->symbols, node->token.value.string,
                             &existing)) {
      sema_error(source_path, node->token.line,
                 "variable '%s' is already declared in this scope\n",
                 node->token.value.string);
      return false;
    }
    if (!SemaSymbol_table_set(&scope->symbols, node->token.value.string,
                              (SemaSymbol){.type = declared_type})) {
      sema_error(source_path, node->token.line,
                 "could not add semantic symbol '%s'\n",
                 node->token.value.string);
      return false;
    }
    node->resolved_type = declared_type;
    return true;
  }
  case ND_ASSIGN: {
    SemaSymbol symbol;
    if (!scope_get(scope, node->token.value.string, &symbol)) {
      sema_error(source_path, node->token.line, "undefined variable '%s'\n",
                 node->token.value.string);
      return false;
    }
    if (!analyze_expression(node->lhs, scope, source_path)) {
      return false;
    }
    if (node->lhs->resolved_type != symbol.type) {
      sema_error(source_path, node->token.line,
                 "assignment type does not match declared type for '%s'; "
                 "use an explicit cast\n",
                 node->token.value.string);
      return false;
    }
    node->resolved_type = symbol.type;
    return true;
  }
  case ND_IF: {
    if (!analyze_expression(node->rhs, scope, source_path)) {
      return false;
    }
    if (node->rhs->resolved_type != VT_BOOLEAN) {
      sema_error(source_path, node->token.line,
                 "if condition must be boolean\n");
      return false;
    }
    if (!analyze_statement(node->lhs, scope, source_path)) {
      return false;
    }
    if (node->else_branch &&
        !analyze_statement(node->else_branch, scope, source_path)) {
      return false;
    }
    return true;
  }
  case ND_WHILE: {
    if (!analyze_expression(node->rhs, scope, source_path)){
      return false;
    }
    if(node->rhs->resolved_type != VT_BOOLEAN){
      sema_error(source_path, node->token.line,"while condition must be boolean\n");
      return false;
    }
    return analyze_statement(node->lhs, scope, source_path);
  }
  case ND_PRINT:
    for (Node *argument = node->lhs; argument; argument = argument->next) {
      if (!analyze_expression(argument, scope, source_path)) {
        return false;
      }
    }
    return true;
  case ND_BLOCK: {
    SemaScope block_scope = {.parent = scope};
    init_SemaSymbol_table(&block_scope.symbols);
    bool success = true;
    for (Node *statement = node->lhs; statement; statement = statement->next) {
      if (!analyze_statement(statement, &block_scope, source_path)) {
        success = false;
        break;
      }
    }
    deinit_SemaSymbol_table(&block_scope.symbols);
    return success;
  }
  default:
    return analyze_expression(node, scope, source_path);
  }
}

bool analyze_program(Node *program, const char *source_path) {
  if (!program || program->kind != ND_PROGRAM) {
    sema_error(source_path, 0, "semantic analysis expected a program\n");
    return false;
  }

  SemaScope root_scope = {0};
  init_SemaSymbol_table(&root_scope.symbols);
  bool success = true;
  for (Node *statement = program->lhs; statement; statement = statement->next) {
    if (!analyze_statement(statement, &root_scope, source_path)) {
      success = false;
      break;
    }
  }
  deinit_SemaSymbol_table(&root_scope.symbols);
  return success;
}
