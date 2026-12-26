#include "olo_sema.h"
#include "olo_error.h"
#include "olo_ht.h"
#include "olo_parse.h"
#include "olo_value.h"
#include <stdio.h>
#include <stdarg.h>
typedef struct {
  ValueType type;
  Node *function;
  Node *structure;
  Node *variable_structure;
} SemaSymbol;
GEN_HT(SemaSymbol, SemaSymbolEntry, SemaSymbolTable)

typedef struct SemaScope SemaScope;
struct SemaScope {
  SemaSymbolTable symbols;
  SemaScope *parent;
  ValueType return_type;
  bool is_function;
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

static SemaScope *scope_function(SemaScope *scope) {
  for (; scope; scope = scope->parent) {
    if (scope->is_function) {
      return scope;
    }
  }
  return NULL;
}

static bool analyze_expression(Node *node, SemaScope *scope,
                               const char *source_path);

static bool analyze_struct_literal(Node *literal, Node *structure,
                                   SemaScope *scope,
                                   const char *source_path) {
  if (!literal || literal->kind != ND_STRUCT_LIT || !structure ||
      structure->kind != ND_STRUCT_DEF) {
    return false;
  }

  for (Node *field = literal->params; field; field = field->next) {
    if (field->kind != ND_FIELD_INIT) {
      sema_error(source_path, field->token.line,
                 "invalid field initializer in struct literal\n");
      return false;
    }

    Node *declared_field = NULL;
    for (Node *candidate = structure->params; candidate;
         candidate = candidate->next) {
      if (strcmp(candidate->token.value.string,
                 field->token.value.string) == 0) {
        declared_field = candidate;
        break;
      }
    }
    if (!declared_field) {
      sema_error(source_path, field->token.line,
                 "unknown field '%s' in struct literal '%s'\n",
                 field->token.value.string,
                 structure->rhs->token.value.string);
      return false;
    }

    for (Node *previous = literal->params; previous != field;
         previous = previous->next) {
      if (strcmp(previous->token.value.string,
                 field->token.value.string) == 0) {
        sema_error(source_path, field->token.line,
                   "field '%s' is initialized more than once\n",
                   field->token.value.string);
        return false;
      }
    }

    if (declared_field->declared_type == TK_IDENTIFIER) {
      if (!declared_field->resolved_structure ||
          field->lhs->kind != ND_STRUCT_LIT ||
          !analyze_struct_literal(field->lhs,
                                  declared_field->resolved_structure,
                                  scope, source_path)) {
        sema_error(source_path, field->token.line,
                   "initializer does not match struct field '%s' in struct '%s'\n",
                   field->token.value.string,
                   structure->rhs->token.value.string);
        return false;
      }
    } else {
      ValueType field_type =
          token_type_to_value_type(declared_field->declared_type);
      if (!analyze_expression(field->lhs, scope, source_path) ||
          field->lhs->resolved_type != field_type) {
        sema_error(source_path, field->token.line,
                   "initializer type does not match field '%s' in struct '%s'\n",
                   field->token.value.string,
                   structure->rhs->token.value.string);
        return false;
      }
    }
  }

  for (Node *declared_field = structure->params; declared_field;
       declared_field = declared_field->next) {
    bool initialized = false;
    for (Node *field = literal->params; field; field = field->next) {
      if (strcmp(field->token.value.string,
                 declared_field->token.value.string) == 0) {
        initialized = true;
        break;
      }
    }
    if (!initialized) {
      sema_error(source_path, literal->token.line,
                 "missing field '%s' in struct literal '%s'\n",
                 declared_field->token.value.string,
                 structure->rhs->token.value.string);
      return false;
    }
  }

  literal->resolved_structure = structure;
  literal->resolved_type = VT_STRUCT;
  return true;
}

static bool register_function(Node *node, SemaScope *scope,
                              const char *source_path) {
  const char *name = node->lhs->token.value.string;
  SemaSymbol existing;
  if (SemaSymbol_table_get(&scope->symbols, name, &existing)) {
    sema_error(source_path, node->token.line,
               "function '%s' is already declared in this scope\n", name);
    return false;
  }
  if (!SemaSymbol_table_set(&scope->symbols, name,
                            (SemaSymbol){.function = node})) {
    sema_error(source_path, node->token.line,
               "could not add semantic symbol '%s'\n", name);
    return false;
  }
  return true;
}

static bool statement_returns(Node *node) {
  if (!node) {
    return false;
  }
  if (node->kind == ND_RETURN) {
    return true;
  }
  if (node->kind == ND_BLOCK) {
    for (Node *statement = node->lhs; statement; statement = statement->next) {
      if (statement_returns(statement)) {
        return true;
      }
    }
  }
  if (node->kind == ND_IF && node->else_branch) {
    return statement_returns(node->lhs) &&
           statement_returns(node->else_branch);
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
    if (symbol.function) {
      sema_error(source_path, node->token.line,
                 "'%s' is a function, not a variable\n",
                 node->token.value.string);
      return false;
    }
    if (symbol.structure && !symbol.variable_structure) {
      sema_error(source_path, node->token.line,
                 "'%s' is a type, not a variable\n",
                 node->token.value.string);
      return false;
    }
    node->resolved_type = symbol.type;
    node->resolved_structure = symbol.variable_structure;
    return true;
  }
  case ND_FN_CALL: {
    SemaSymbol symbol;
    if (!scope_get(scope, node->token.value.string, &symbol) ||
        !symbol.function) {
      sema_error(source_path, node->token.line, "undefined function '%s'\n",
                 node->token.value.string);
      return false;
    }

    Node *parameter = symbol.function->params;
    Node *argument = node->lhs;
    while (parameter && argument) {
      if (!analyze_expression(argument, scope, source_path)) {
        return false;
      }
      ValueType parameter_type =
          token_type_to_value_type(parameter->declared_type);
      if (argument->resolved_type != parameter_type) {
        sema_error(source_path, argument->token.line,
                   "argument type does not match parameter '%s' in call to "
                   "'%s'\n",
                   parameter->token.value.string, node->token.value.string);
        return false;
      }
      parameter = parameter->next;
      argument = argument->next;
    }
    if (parameter || argument) {
      sema_error(source_path, node->token.line,
                 "function '%s' called with the wrong number of arguments\n",
                 node->token.value.string);
      return false;
    }
    node->resolved_type =
        symbol.function->declared_type == TK_NIL
            ? VT_NIL
            : token_type_to_value_type(symbol.function->declared_type);
    return true;
  }
  case ND_STRUCT_LIT: {
    for (Node *field = node->params; field; field = field->next) {
      if (field->kind != ND_FIELD_INIT ||
          !analyze_expression(field->lhs, scope, source_path)) {
        sema_error(source_path, field ? field->token.line : node->token.line,
                   "invalid struct field initializer\n");
        return false;
      }
    }
    node->resolved_type = VT_STRUCT;
    return true;
  }
  case ND_FIELD_INIT:
    if (!analyze_expression(node->lhs, scope, source_path)) {
      return false;
    }
    node->resolved_type = node->lhs->resolved_type;
    return true;
  case ND_MEMBER: {
    if (!analyze_expression(node->lhs, scope, source_path)) {
      return false;
    }
    if (!node->lhs->resolved_structure) {
      sema_error(source_path, node->token.line,
                 "member access requires a struct value\n");
      return false;
    }

    Node *structure = node->lhs->resolved_structure;
    for (Node *field = structure->params; field; field = field->next) {
      if (strcmp(field->token.value.string,
                 node->token.value.string) == 0) {
        if (field->declared_type == TK_IDENTIFIER) {
          if (!field->resolved_structure) {
            sema_error(source_path, node->token.line,
                       "field '%s' has an unresolved struct type\n",
                       node->token.value.string);
            return false;
          }
          node->resolved_type = VT_STRUCT;
          node->resolved_structure = field->resolved_structure;
        } else {
          node->resolved_type =
              token_type_to_value_type(field->declared_type);
          node->resolved_structure = NULL;
        }
        return true;
      }
    }

    sema_error(source_path, node->token.line,
               "struct '%s' has no field '%s'\n",
               structure->rhs->token.value.string,
               node->token.value.string);
    return false;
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
  case ND_RETURN: {
    SemaScope *function_scope = scope_function(scope);
    if (!function_scope) {
      sema_error(source_path, node->token.line,
                 "return statement is only valid inside a function\n");
      return false;
    }
    if (node->lhs) {
      if (function_scope->return_type == VT_NIL) {
        sema_error(source_path, node->token.line,
                   "function without a return type cannot return a value\n");
        return false;
      }
      if (!analyze_expression(node->lhs, scope, source_path)) {
        return false;
      }
      if (node->lhs->resolved_type != function_scope->return_type) {
        sema_error(source_path, node->token.line,
                   "return type does not match the function return type\n");
        return false;
      }
    } else if (function_scope->return_type != VT_NIL) {
      sema_error(source_path, node->token.line,
                 "function must return a value\n");
      return false;
    }
    node->resolved_type = function_scope->return_type;
    return true;
  }
  case ND_VAR_DECL: {
    ValueType declared_type = token_type_to_value_type(node->declared_type);
    SemaSymbol declared_symbol = {0};

    if (node->declared_type == TK_IDENTIFIER) {
      if (!scope_get(scope, node->type_token.value.string, &declared_symbol) ||
          !declared_symbol.structure) {
        sema_error(source_path, node->token.line,
                   "undefined struct type '%s'\n",
                   node->type_token.value.string);
        return false;
      }
      if (!node->lhs || node->lhs->kind != ND_STRUCT_LIT) {
        sema_error(source_path, node->token.line,
                   "variable of struct type '%s' must use a struct literal "
                   "initializer\n",
                   node->type_token.value.string);
        return false;
      }
      if (!analyze_struct_literal(node->lhs, declared_symbol.structure,
                                  scope, source_path)) {
        return false;
      }
    } else {
      if (declared_type == VT_INVALID) {
        sema_error(source_path, node->token.line,
                   "unsupported declared type\n");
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
    }

    SemaSymbol existing;
    if (SemaSymbol_table_get(&scope->symbols, node->token.value.string,
                             &existing)) {
      sema_error(source_path, node->token.line,
                 "variable '%s' is already declared in this scope\n",
                 node->token.value.string);
      return false;
    }
    SemaSymbol variable_symbol = {0};
    if (node->declared_type == TK_IDENTIFIER) {
      variable_symbol.variable_structure = declared_symbol.structure;
    } else {
      variable_symbol.type = declared_type;
    }
    if (!SemaSymbol_table_set(&scope->symbols, node->token.value.string,
                              variable_symbol)) {
      sema_error(source_path, node->token.line,
                 "could not add semantic symbol '%s'\n",
                 node->token.value.string);
      return false;
    }
    node->resolved_type = node->declared_type == TK_IDENTIFIER
                              ? VT_STRUCT
                              : declared_type;
    node->resolved_structure = declared_symbol.structure;
    return true;
  }
  case ND_ASSIGN: {
    Node *target = node->rhs;
    if (!target || (target->kind != ND_VARIABLE && target->kind != ND_MEMBER)) {
      sema_error(source_path, node->token.line,
                 "assignment target must be a variable or struct member\n");
      return false;
    }

    if (!analyze_expression(target, scope, source_path)) {
      return false;
    }
    if (target->resolved_type == VT_STRUCT) {
      if (!node->lhs || node->lhs->kind != ND_STRUCT_LIT ||
          !analyze_struct_literal(node->lhs, target->resolved_structure, scope,
                                  source_path)) {
        sema_error(source_path, node->token.line,
                   "assignment value is not a matching struct literal\n");
        return false;
      }
    } else if (!analyze_expression(node->lhs, scope, source_path)) {
      return false;
    } else if (node->lhs->resolved_type != target->resolved_type) {
      sema_error(source_path, node->token.line,
                 "assignment type does not match target '%s'; "
                 "use an explicit cast\n",
                 node->token.value.string);
      return false;
    }
    node->resolved_type = target->resolved_type;
    node->resolved_structure = target->resolved_structure;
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
  case ND_FN_DECL: {
    const char *name = node->lhs->token.value.string;
    SemaSymbol symbol;
    if (!SemaSymbol_table_get(&scope->symbols, name, &symbol) ||
        symbol.function != node) {
      if (!register_function(node, scope, source_path)) {
        return false;
      }
    }

    ValueType return_type =
        node->declared_type == TK_NIL
            ? VT_NIL
            : token_type_to_value_type(node->declared_type);
    SemaScope function_scope = {
        .parent = scope, .return_type = return_type, .is_function = true};
    init_SemaSymbol_table(&function_scope.symbols);
    for (Node *parameter = node->params; parameter;
         parameter = parameter->next) {
      SemaSymbol existing;
      ValueType type = token_type_to_value_type(parameter->declared_type);
      if (type == VT_INVALID) {
        sema_error(source_path, parameter->token.line,
                   "unsupported parameter type\n");
        deinit_SemaSymbol_table(&function_scope.symbols);
        return false;
      }
      if (SemaSymbol_table_get(&function_scope.symbols,
                               parameter->token.value.string, &existing)) {
        sema_error(source_path, parameter->token.line,
                   "parameter '%s' is already declared\n",
                   parameter->token.value.string);
        deinit_SemaSymbol_table(&function_scope.symbols);
        return false;
      }
      if (!SemaSymbol_table_set(
              &function_scope.symbols, parameter->token.value.string,
              (SemaSymbol){.type = type})) {
        sema_error(source_path, parameter->token.line,
                   "could not add semantic symbol '%s'\n",
                   parameter->token.value.string);
        deinit_SemaSymbol_table(&function_scope.symbols);
        return false;
      }
    }
    bool success = analyze_statement(node->rhs, &function_scope, source_path);
    if (success && return_type != VT_NIL && !statement_returns(node->rhs)) {
      sema_error(source_path, node->token.line,
                 "function '%s' must return a value on every path\n", name);
      success = false;
    }
    deinit_SemaSymbol_table(&function_scope.symbols);
    return success;
  }
  case ND_STRUCT_DEF: {
    if (scope->parent) {
      sema_error(source_path, node->token.line,
                 "struct definitions are only allowed at the top level\n");
      return false;
    }

    const char *name = node->rhs->token.value.string;
    SemaSymbol existing;
    if (SemaSymbol_table_get(&scope->symbols, name, &existing)) {
      sema_error(source_path, node->token.line,
                 "struct '%s' is already declared in this scope\n", name);
      return false;
    }

    for (Node *field = node->params; field; field = field->next) {
      if (field->declared_type == TK_IDENTIFIER) {
        SemaSymbol field_type_symbol;
        if (!scope_get(scope, field->type_token.value.string,
                       &field_type_symbol) ||
            !field_type_symbol.structure) {
          sema_error(source_path, field->token.line,
                     "undefined struct type '%s' for field '%s'\n",
                     field->type_token.value.string,
                     field->token.value.string);
          return false;
        }
        field->resolved_structure = field_type_symbol.structure;
      } else if (token_type_to_value_type(field->declared_type) == VT_INVALID) {
        sema_error(source_path, field->token.line,
                   "unsupported field type in struct '%s'\n", name);
        return false;
      }
      for (Node *previous = node->params; previous != field;
           previous = previous->next) {
        if (strcmp(previous->token.value.string,
                   field->token.value.string) == 0) {
          sema_error(source_path, field->token.line,
                     "field '%s' is already declared in struct '%s'\n",
                     field->token.value.string, name);
          return false;
        }
      }
    }

    if (!SemaSymbol_table_set(&scope->symbols, name,
                              (SemaSymbol){.structure = node})) {
      sema_error(source_path, node->token.line,
                 "could not add semantic symbol '%s'\n", name);
      return false;
    }
    return true;
  }
  case ND_STRUCT_LIT:
  case ND_FIELD_INIT:
    return analyze_expression(node, scope, source_path);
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
    if (statement->kind == ND_FN_DECL) {
      success = register_function(statement, &root_scope, source_path);
    } else if (statement->kind == ND_STRUCT_DEF) {
      success = analyze_statement(statement, &root_scope, source_path);
    } else if (statement->kind == ND_VAR_DECL) {
      ValueType type = token_type_to_value_type(statement->declared_type);
      SemaSymbol existing;
      SemaSymbol variable_symbol = {0};

      if (statement->declared_type == TK_IDENTIFIER) {
        if (!SemaSymbol_table_get(&root_scope.symbols,
                                  statement->type_token.value.string,
                                  &existing) ||
            !existing.structure) {
          sema_error(source_path, statement->token.line,
                     "undefined struct type '%s'\n",
                     statement->type_token.value.string);
          success = false;
        } else {
          variable_symbol.variable_structure = existing.structure;
        }
      } else if (type == VT_INVALID) {
        sema_error(source_path, statement->token.line,
                   "unsupported declared type\n");
        success = false;
      } else {
        variable_symbol.type = type;
      }

      if (success && SemaSymbol_table_get(&root_scope.symbols,
                                          statement->token.value.string,
                                          &existing)) {
        sema_error(source_path, statement->token.line,
                   "global '%s' is already declared\n",
                   statement->token.value.string);
        success = false;
      } else if (success && !SemaSymbol_table_set(
                                &root_scope.symbols,
                                statement->token.value.string,
                                variable_symbol)) {
        sema_error(source_path, statement->token.line,
                   "could not add semantic symbol '%s'\n",
                   statement->token.value.string);
        success = false;
      }
    } else {
      sema_error(source_path, statement->token.line,
                 "only function, struct, and variable declarations are "
                 "allowed at the top level\n");
      success = false;
    }
    if (!success)
      break;
  }
  if (success) {
    SemaSymbol entry;
    if (!SemaSymbol_table_get(&root_scope.symbols, "main", &entry) ||
        !entry.function) {
      sema_error(source_path, 0, "program must declare fn main() {}\n");
      success = false;
    } else if (entry.function->params ||
               entry.function->declared_type != TK_NIL) {
      sema_error(source_path, entry.function->token.line,
                 "main must take no parameters and return no value\n");
      success = false;
    }
  }
  for (Node *statement = program->lhs; statement; statement = statement->next) {
    if (!success)
      break;
    if (statement->kind == ND_VAR_DECL) {
      if (statement->declared_type == TK_IDENTIFIER) {
        SemaSymbol declared_symbol;
        if (!SemaSymbol_table_get(&root_scope.symbols,
                                  statement->type_token.value.string,
                                  &declared_symbol) ||
            !declared_symbol.structure ||
            !statement->lhs || statement->lhs->kind != ND_STRUCT_LIT ||
            !analyze_struct_literal(statement->lhs, declared_symbol.structure,
                                    &root_scope, source_path)) {
          success = false;
          break;
        }
        statement->resolved_type = VT_STRUCT;
        statement->resolved_structure = declared_symbol.structure;
      } else {
        if (!analyze_expression(statement->lhs, &root_scope, source_path)) {
          success = false;
          break;
        }
        if (statement->lhs->resolved_type !=
            token_type_to_value_type(statement->declared_type)) {
          sema_error(source_path, statement->token.line,
                     "initializer type does not match declared type for '%s'; "
                     "use an explicit cast\n",
                     statement->token.value.string);
          success = false;
          break;
        }
        statement->resolved_type =
            token_type_to_value_type(statement->declared_type);
      }
    }
  }
  for (Node *statement = program->lhs; statement; statement = statement->next) {
    if (!success)
      break;
    if (statement->kind == ND_FN_DECL &&
        !analyze_statement(statement, &root_scope, source_path)) {
      success = false;
      break;
    }
  }
  deinit_SemaSymbol_table(&root_scope.symbols);
  return success;
}
