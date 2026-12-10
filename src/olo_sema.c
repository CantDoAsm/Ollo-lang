#include "olo_sema.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct SemaSymbol SemaSymbol;
struct SemaSymbol {
  const char *name;
  ValueType type;
  SemaSymbol *next;
};

static bool is_numeric(ValueType type) {
  return type == VT_INT || type == VT_DEC;
}

static ValueType token_type_to_value_type(TokenType type) {
  switch (type) {
  case TK_INT:
    return VT_INT;
  case TK_FLOAT:
    return VT_DEC;
  default:
    return VT_INVALID;
  }
}

static SemaSymbol *find_symbol(SemaSymbol *symbols, const char *name) {
  for (SemaSymbol *symbol = symbols; symbol; symbol = symbol->next) {
    if (strcmp(symbol->name, name) == 0) {
      return symbol;
    }
  }
  return NULL;
}

static bool analyze_expression(Node *node, SemaSymbol *symbols);

static bool analyze_expression(Node *node, SemaSymbol *symbols) {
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
  case ND_VARIABLE: {
    SemaSymbol *symbol = find_symbol(symbols, node->token.value.string);
    if (!symbol) {
      fprintf(stderr, "ollo: undefined variable '%s'\n",
              node->token.value.string);
      return false;
    }
    node->resolved_type = symbol->type;
    return true;
  }
  case ND_CAST: {
    ValueType target_type = token_type_to_value_type(node->declared_type);
    if (target_type == VT_INVALID) {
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

static bool analyze_statement(Node *node, SemaSymbol **symbols) {
  switch (node->kind) {
  case ND_VAR_DECL: {
    ValueType declared_type = token_type_to_value_type(node->declared_type);
    if (declared_type == VT_INVALID) {
      fprintf(stderr, "ollo: unsupported declared type\n");
      return false;
    }
    if (!analyze_expression(node->lhs, *symbols)) {
      return false;
    }
    if (node->lhs->resolved_type != declared_type) {
      fprintf(stderr,
              "ollo: initializer type does not match declared type for '%s'; "
              "use an explicit cast\n",
              node->token.value.string);
      return false;
    }
    SemaSymbol *symbol = malloc(sizeof(*symbol));
    if (!symbol) {
      fprintf(stderr, "ollo: could not allocate semantic symbol\n");
      return false;
    }
    symbol->name = node->token.value.string;
    symbol->type = declared_type;
    symbol->next = *symbols;
    *symbols = symbol;
    node->resolved_type = declared_type;
    return true;
  }
  case ND_PRINT:
    for (Node *argument = node->lhs; argument; argument = argument->next) {
      if (!analyze_expression(argument, *symbols)) {
        return false;
      }
    }
    return true;
  default:
    return analyze_expression(node, *symbols);
  }
}

bool analyze_program(Node *program) {
  if (!program || program->kind != ND_PROGRAM) {
    fprintf(stderr, "ollo: semantic analysis expected a program\n");
    return false;
  }

  SemaSymbol *symbols = NULL;
  bool success = true;
  for (Node *statement = program->lhs; statement; statement = statement->next) {
    if (!analyze_statement(statement, &symbols)) {
      success = false;
      break;
    }
  }
  while (symbols) {
    SemaSymbol *next = symbols->next;
    free(symbols);
    symbols = next;
  }
  return success;
}
