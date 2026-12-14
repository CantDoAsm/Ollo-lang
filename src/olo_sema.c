#include "olo_sema.h"
#include "olo_ht.h"
#include "olo_value.h"
#include <stdio.h>
typedef struct {
  ValueType type;
} SemaSymbol;
GEN_HT(SemaSymbol, SemaSymbolEntry, SemaSymbolTable)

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
  default:
    return VT_INVALID;
  }
}

static bool analyze_expression(Node *node, SemaSymbolTable *symbols) {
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
  case ND_SV:
    node->resolved_type = VT_SV;
    return true;
  case ND_VARIABLE: {
    SemaSymbol symbol;
    if (!SemaSymbol_table_get(symbols, node->token.value.string, &symbol)) {
      fprintf(stderr, "ollo: undefined variable '%s'\n",
              node->token.value.string);
      return false;
    }
    node->resolved_type = symbol.type;
    return true;
  }
  case ND_CAST: {
    ValueType target_type = token_type_to_value_type(node->declared_type);
    if (target_type == VT_INVALID || target_type == VT_SV) {
      fprintf(stderr, "ollo: cast requires a numeric value and numeric type\n");
      return false;
    }
    if (!analyze_expression(node->lhs, symbols)) {
      return false;
    }
    if (!is_numeric(node->lhs->resolved_type)) {
      fprintf(stderr, "ollo: cast requires a numeric value and numeric type\n");
      return false;
    }
    node->resolved_type = target_type;
    return true;
  }
  case ND_BINARY: {
    if (!analyze_expression(node->lhs, symbols) ||
        !analyze_expression(node->rhs, symbols)) {
      return false;
    }
    if (!is_numeric(node->lhs->resolved_type) ||
        node->lhs->resolved_type != node->rhs->resolved_type) {
      fprintf(stderr,
              "ollo: arithmetic operands must have the same numeric type; "
              "use an explicit cast\n");
      return false;
    }
    node->resolved_type = node->lhs->resolved_type;
    return true;
  }
  default:
    fprintf(stderr, "ollo: expected an expression during semantic analysis\n");
    return false;
  }
}

static bool analyze_statement(Node *node, SemaSymbolTable *symbols) {
  switch (node->kind) {
  case ND_VAR_DECL: {
    ValueType declared_type = token_type_to_value_type(node->declared_type);
    if (declared_type == VT_INVALID) {
      fprintf(stderr, "ollo: unsupported declared type\n");
      return false;
    }
    if (!analyze_expression(node->lhs, symbols)) {
      return false;
    }
    if (node->lhs->resolved_type != declared_type) {
      fprintf(stderr,
              "ollo: initializer type does not match declared type for '%s'; "
              "use an explicit cast\n",
              node->token.value.string);
      return false;
    }
    if (!SemaSymbol_table_set(symbols, node->token.value.string,
                              (SemaSymbol){.type = declared_type})) {
      fprintf(stderr, "ollo: could not add semantic symbol '%s'\n",
              node->token.value.string);
      return false;
    }
    node->resolved_type = declared_type;
    return true;
  }
  case ND_PRINT:
    for (Node *argument = node->lhs; argument; argument = argument->next) {
      if (!analyze_expression(argument, symbols)) {
        return false;
      }
    }
    return true;
  default:
    return analyze_expression(node, symbols);
  }
}

bool analyze_program(Node *program) {
  if (!program || program->kind != ND_PROGRAM) {
    fprintf(stderr, "ollo: semantic analysis expected a program\n");
    return false;
  }

  SemaSymbolTable symbols = {0};
  init_SemaSymbol_table(&symbols);
  bool success = true;
  for (Node *statement = program->lhs; statement; statement = statement->next) {
    if (!analyze_statement(statement, &symbols)) {
      success = false;
      break;
    }
  }
  deinit_SemaSymbol_table(&symbols);
  return success;
}
