#include "olo_compile.h"
#include "common.h"
#include "olo_bytecode.h"
#include "olo_error.h"
#include "olo_ht.h"
#include "olo_lexer.h"
#include "olo_parse.h"
#include "olo_value.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
GEN_HT_IMPL(Symbol, SymbolEntry, SymbolTable)
bool init_compiler(olo_Compiler *compiler, const char *source) {
  compiler->next_slot = 0;
  compiler->local_count = 0;
  compiler->scope = NULL;
  compiler->call_fixups = NULL;
  compiler->call_fixup_count = 0;
  compiler->call_fixup_capacity = 0;
  init_bytecode(&compiler->bytecode);
  init_Symbol_table(&compiler->symbol_table);
  if (!init_parser(&compiler->parser, source)) {
    return false;
  }
  return true;
}
void deinit_compiler(olo_Compiler *compiler) {
  deinit_bytecode(&compiler->bytecode);
  deinit_Symbol_table(&compiler->symbol_table);
  free(compiler->call_fixups);
  deinit_parser(&compiler->parser);
}

static void compile_error(olo_Compiler *compiler, Node *node, const char *fmt,
                          ...) {
  va_list args;
  va_start(args, fmt);
  olo_vreport_error(compiler->parser.lexer.source_path,
                    node ? node->token.line : 0, fmt, args);
  va_end(args);
}

static size_t emit_jump(olo_Compiler *compiler, OpCode opcode, size_t line) {
  size_t operand_offset = compiler->bytecode.code.count;
  add_opcode(&compiler->bytecode, opcode, line);
  for (size_t i = 0; i < OFFSET_SIZE; ++i) {
    append_olo_u8_da(&compiler->bytecode.code, 0);
  }
  return operand_offset;
}

static void patch_jump(olo_Compiler *compiler, size_t operand_offset,
                       size_t target) {
  for (size_t i = 0; i < OFFSET_SIZE; ++i) {
    compiler->bytecode.code.items[operand_offset + 1 + i] =
        (olo_u8)((target >> (i * 8)) & 0xFF);
  }
}

static void patch_offset(olo_Compiler *compiler, size_t operand_offset,
                         size_t target) {
  for (size_t i = 0; i < OFFSET_SIZE; ++i) {
    compiler->bytecode.code.items[operand_offset + i] =
        (olo_u8)((target >> (i * 8)) & 0xFF);
  }
}

static bool add_call_fixup(olo_Compiler *compiler, size_t operand_offset,
                           const char *name, Node *node) {
  if (compiler->call_fixup_count == compiler->call_fixup_capacity) {
    size_t capacity =
        compiler->call_fixup_capacity ? compiler->call_fixup_capacity * 2 : 8;
    FunctionCallFixup *fixups =
        realloc(compiler->call_fixups, capacity * sizeof(*fixups));
    if (!fixups) {
      compile_error(compiler, node, "could not allocate function call fixup\n");
      return false;
    }
    compiler->call_fixups = fixups;
    compiler->call_fixup_capacity = capacity;
  }
  compiler->call_fixups[compiler->call_fixup_count++] =
      (FunctionCallFixup){operand_offset, name, node};
  return true;
}

static bool compiler_scope_get(olo_Compiler *compiler, const char *name,
                               Symbol *symbol) {
  for (CompilerScope *scope = compiler->scope; scope; scope = scope->parent) {
    if (Symbol_table_get(&scope->symbols, name, symbol)) {
      return true;
    }
  }
  return Symbol_table_get(&compiler->symbol_table, name, symbol);
}

static bool node_produces_value(NodeKind kind) {
  return kind == ND_BINARY || kind == ND_UNARY || kind == ND_INT ||
         kind == ND_FLOAT || kind == ND_BOOL || kind == ND_SV ||
         kind == ND_CAST || kind == ND_VARIABLE || kind == ND_FN_CALL ||
         kind == ND_MEMBER || kind == ND_STRUCT_LIT;
}

static ValueType compiler_type_from_token(TokenType type) {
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

bool compile_node(olo_Compiler *compiler, Node *node) {
  if (node == NULL)
    return false;
  switch (node->kind) {
  case ND_PROGRAM: {
    Node *entry = NULL;
    for (Node *statement = node->lhs; statement; statement = statement->next) {
      if (statement->kind == ND_FN_DECL &&
          strcmp(statement->lhs->token.value.string, "main") == 0) {
        entry = statement;
      } else if (statement->kind == ND_VAR_DECL) {
        if (compiler->next_slot > UINT8_MAX) {
          compile_error(compiler, statement, "too many global variables\n");
          return false;
        }
        if (!Symbol_table_set(
                &compiler->symbol_table, statement->token.value.string,
                (Symbol){.slot = compiler->next_slot++,
                         .type = statement->resolved_type})) {
          compile_error(compiler, statement, "could not add global '%s'\n",
                        statement->token.value.string);
          return false;
        }
      }
    }
    if (!entry) {
      compile_error(compiler, node, "program must declare fn main() {}\n");
      return false;
    }
    for (Node *statement = node->lhs; statement; statement = statement->next) {
      if (statement->kind == ND_VAR_DECL && !compile_node(compiler, statement))
        return false;
    }
    add_opcode(&compiler->bytecode, OC_CALL, entry->token.line);
    size_t operand_offset = compiler->bytecode.code.count;
    for (size_t i = 0; i < OFFSET_SIZE; ++i) {
      append_olo_u8_da(&compiler->bytecode.code, 0);
    }
    append_olo_u8_da(&compiler->bytecode.code, 0);
    if (!add_call_fixup(compiler, operand_offset, "main", entry)) {
      return false;
    }
    add_opcode(&compiler->bytecode, OC_POP, entry->token.line);
    add_opcode(&compiler->bytecode, OC_EXIT, entry->token.line);
    for (Node *statement = node->lhs; statement != NULL;
         statement = statement->next) {
      if (statement->kind == ND_FN_DECL && !compile_node(compiler, statement)) {
        return false;
      }
    }
    for (size_t i = 0; i < compiler->call_fixup_count; ++i) {
      FunctionCallFixup fixup = compiler->call_fixups[i];
      Symbol function;
      if (!Symbol_table_get(&compiler->symbol_table, fixup.name, &function) ||
          !function.function) {
        compile_error(compiler, fixup.node, "undefined function '%s'\n",
                      fixup.name);
        return false;
      }
      if (function.slot > MAX_CONSTANTS) {
        compile_error(compiler, fixup.node,
                      "function address exceeds bytecode offset limit\n");
        return false;
      }
      patch_offset(compiler, fixup.operand_offset, function.slot);
    }
    return true;
  }
  case ND_BLOCK: {
    size_t local_base = compiler->local_count;
    CompilerScope block_scope = {.parent = compiler->scope};
    init_Symbol_table(&block_scope.symbols);
    compiler->scope = &block_scope;
    bool success = true;
    for (Node *statement = node->lhs; statement; statement = statement->next) {
      if (!compile_node(compiler, statement)) {
        success = false;
        break;
      }
      if (node_produces_value(statement->kind)) {
        add_opcode(&compiler->bytecode, OC_POP, statement->token.line);
      }
    }
    if (success) {
      size_t locals_to_pop = compiler->local_count - local_base;
      for (size_t i = 0; i < locals_to_pop; ++i) {
        add_opcode(&compiler->bytecode, OC_POP, node->token.line);
      }
    }
    compiler->local_count = local_base;
    compiler->scope = block_scope.parent;
    deinit_Symbol_table(&block_scope.symbols);
    return success;
  }
  case ND_INT: {
    olo_i64 index =
        add_const(&compiler->bytecode, NUM_AS_VAL(node->token.value.integer));
    if (index < 0) {
      compile_error(compiler, node, "too many constants\n");
      return false;
    }
    emit_const(&compiler->bytecode, (size_t)index, node->token.line);
    return true;
  case ND_FLOAT:
    index =
        add_const(&compiler->bytecode, DEC_AS_VAL(node->token.value.decimal));
    if (index < 0) {
      compile_error(compiler, node, "too many constants\n");
      return false;
    }
    emit_const(&compiler->bytecode, (size_t)index, node->token.line);
    return true;
  }
  case ND_BOOL: {
    add_opcode(&compiler->bytecode,
               node->token.type == TK_TRUE ? OC_TRUE : OC_FALSE,
               node->token.line);
    return true;
  }
  case ND_SV: {
    char *literal = arena_strdup(&compiler->bytecode.str_literals,
                                 node->token.value.string);
    olo_i64 index = add_const(&compiler->bytecode, CSTR_AS_VAL(literal));
    if (index < 0) {
      compile_error(compiler, node, "too many constants\n");
      return false;
    }
    emit_const(&compiler->bytecode, (size_t)index, node->token.line);
    return true;
  }
  case ND_STRUCT_LIT: {
    Node *structure = node->resolved_structure;
    if (!structure || structure->kind != ND_STRUCT_DEF) {
      compile_error(compiler, node, "struct literal has no resolved type\n");
      return false;
    }

    size_t field_count = 0;
    for (Node *field = structure->params; field; field = field->next) {
      if (field_count == UINT8_MAX) {
        compile_error(compiler, node, "struct has too many fields\n");
        return false;
      }
      field_count++;
    }

    for (Node *field = structure->params; field; field = field->next) {
      Node *initializer = NULL;
      for (Node *candidate = node->params; candidate;
           candidate = candidate->next) {
        if (strcmp(candidate->token.value.string,
                   field->token.value.string) == 0) {
          initializer = candidate;
          break;
        }
      }
      if (!initializer || !initializer->lhs ||
          !compile_node(compiler, initializer->lhs)) {
        compile_error(compiler, node,
                      "missing or invalid field '%s' in struct literal\n",
                      field->token.value.string);
        return false;
      }
    }

    add_opcode(&compiler->bytecode, OC_STRUCT, node->token.line);
    append_olo_u8_da(&compiler->bytecode.code, (olo_u8)field_count);
    return true;
  }
  case ND_MEMBER: {
    if (!compile_node(compiler, node->lhs)) {
      return false;
    }
    if (!node->lhs->resolved_structure) {
      compile_error(compiler, node, "member access requires a struct value\n");
      return false;
    }

    size_t field_offset = 0;
    for (Node *field = node->lhs->resolved_structure->params; field;
         field = field->next) {
      if (strcmp(field->token.value.string,
                 node->token.value.string) == 0) {
        if (field_offset > UINT8_MAX) {
          compile_error(compiler, node, "struct field offset is too large\n");
          return false;
        }
        add_opcode(&compiler->bytecode, OC_GET_FIELD, node->token.line);
        append_olo_u8_da(&compiler->bytecode.code, (olo_u8)field_offset);
        return true;
      }
      field_offset++;
    }

    compile_error(compiler, node, "unknown struct field '%s'\n",
                  node->token.value.string);
    return false;
  }
  case ND_CAST: {
    if (!compile_node(compiler, node->lhs)) {
      return false;
    }
    if (node->lhs->resolved_type != node->resolved_type) {
      add_opcode(&compiler->bytecode,
                 node->resolved_type == VT_DEC ? OC_I2F : OC_F2I,
                 node->token.line);
    }
    return true;
  }
  case ND_FN_CALL: {
    size_t argument_count = 0;
    for (Node *argument = node->lhs; argument; argument = argument->next) {
      if (argument_count == UINT8_MAX) {
        compile_error(compiler, node, "function call has too many arguments\n");
        return false;
      }
      argument_count++;
    }
    for (Node *argument = node->lhs; argument; argument = argument->next) {
      if (!compile_node(compiler, argument)) {
        return false;
      }
    }
    add_opcode(&compiler->bytecode, OC_CALL, node->token.line);
    size_t operand_offset = compiler->bytecode.code.count;
    for (size_t i = 0; i < OFFSET_SIZE; ++i) {
      append_olo_u8_da(&compiler->bytecode.code, 0);
    }
    append_olo_u8_da(&compiler->bytecode.code, (olo_u8)argument_count);
    return add_call_fixup(compiler, operand_offset, node->token.value.string,
                          node);
  }
  case ND_RETURN: {
    if (node->lhs) {
      if (!compile_node(compiler, node->lhs)) {
        return false;
      }
    } else {
      olo_i64 index =
          add_const(&compiler->bytecode, (Value){.type = VT_NIL});
      if (index < 0) {
        compile_error(compiler, node, "too many constants\n");
        return false;
      }
      emit_const(&compiler->bytecode, (size_t)index, node->token.line);
    }
    add_opcode(&compiler->bytecode, OC_RETURN, node->token.line);
    return true;
  }
  case ND_UNARY: {
    if (!compile_node(compiler, node->lhs)) {
      return false;
    }
    if (node->token.type != TK_NOT) {
      compile_error(compiler, node, "unknown unary operator '%d'\n",
                    node->token.type);
      return false;
    }
    add_opcode(&compiler->bytecode, OC_NOT, node->token.line);
    return true;
  }
  case ND_BINARY: {
    if (!compile_node(compiler, node->lhs) ||
        !compile_node(compiler, node->rhs)) {
      return false;
    }
    OpCode opcode;
    switch (node->token.type) {
    case TK_ADD:
      opcode = node->resolved_type == VT_DEC ? OC_FADD : OC_IADD;
      break;
    case TK_SUB:
      opcode = OC_SUB;
      break;
    case TK_MULT:
      opcode = OC_MULT;
      break;
    case TK_DIV:
      opcode = node->resolved_type == VT_DEC ? OC_FDIV : OC_IDIV;
      break;
    case TK_AND:
      opcode = OC_AND;
      break;
    case TK_OR:
      opcode = OC_OR;
      break;
    case TK_LESS:
      opcode = OC_LESS;
      break;
    case TK_HIGHER:
      opcode = OC_HIGHER;
      break;
    case TK_LESS_EQ:
      opcode = OC_LESS_EQ;
      break;
    case TK_HIGHER_EQ:
      opcode = OC_HIGHER_EQ;
      break;
    case TK_EQ_EQ:
      opcode = OC_EQ;
      break;
    case TK_NEQ:
      opcode = OC_NEQ;
      break;
    default:
      compile_error(compiler, node, "unknown operator '%d'\n",
                    node->token.type);
      return false;
    }
    add_opcode(&compiler->bytecode, opcode, node->token.line);
    return true;
  }
  case ND_VAR_DECL: {
    char *name = node->token.value.string;
    ValueType declared_type = node->resolved_type;
    if (!compile_node(compiler, node->lhs)) {
      return false;
    }

    if (compiler->scope) {
      if (compiler->local_count > UINT8_MAX) {
        compile_error(compiler, node, "too many local variables\n");
        return false;
      }
      if (!Symbol_table_set(
              &compiler->scope->symbols, name,
              (Symbol){.slot = compiler->local_count,
                       .type = declared_type,
                       .local = true})) {
        compile_error(compiler, node, "could not add local variable '%s'\n",
                      name);
        return false;
      }
      compiler->local_count++;
      compiler->scope->local_count++;
      return true;
    }
    Symbol symbol;
    if (!Symbol_table_get(&compiler->symbol_table, name, &symbol)) {
      if (compiler->next_slot > UINT8_MAX) {
        compile_error(compiler, node, "too many global variables\n");
        return false;
      }
      symbol = (Symbol){.slot = compiler->next_slot++,
                        .type = declared_type};
      if (!Symbol_table_set(&compiler->symbol_table, name, symbol)) {
        compile_error(compiler, node, "could not add global variable '%s'\n",
                      name);
        return false;
      }
    } else if (symbol.function) {
      compile_error(compiler, node, "'%s' is a function, not a variable\n",
                    name);
      return false;
    }
    add_opcode(&compiler->bytecode, OC_SET_GLOBAL, node->token.line);
    append_olo_u8_da(&compiler->bytecode.code, (olo_u8)symbol.slot);
    return true;
  }
  case ND_ASSIGN: {
    if (node->rhs && node->rhs->kind == ND_MEMBER) {
      Node *target = node->rhs;
      Node *owner = target->lhs;
      if (!owner || !owner->resolved_structure ||
          !compile_node(compiler, owner) || !compile_node(compiler, node->lhs)) {
        compile_error(compiler, node, "invalid struct member assignment\n");
        return false;
      }

      size_t field_offset = 0;
      for (Node *field = owner->resolved_structure->params; field;
           field = field->next, field_offset++) {
        if (strcmp(field->token.value.string,
                   target->token.value.string) == 0) {
          if (field_offset > UINT8_MAX) {
            compile_error(compiler, target, "struct field offset is too large\n");
            return false;
          }
          add_opcode(&compiler->bytecode, OC_SET_FIELD, target->token.line);
          append_olo_u8_da(&compiler->bytecode.code,
                           (olo_u8)field_offset);
          return true;
        }
      }

      compile_error(compiler, target, "unknown struct field '%s'\n",
                    target->token.value.string);
      return false;
    }

    Symbol symbol;
    const char *name = node->token.value.string;
    if (!compiler_scope_get(compiler, name, &symbol)) {
      compile_error(compiler, node, "undefined variable '%s'\n", name);
      return false;
    }
    if (symbol.function) {
      compile_error(compiler, node, "'%s' is a function, not a variable\n",
                    name);
      return false;
    }
    if (!compile_node(compiler, node->lhs)) {
      return false;
    }
    add_opcode(&compiler->bytecode, symbol.local ? OC_SET_LOCAL : OC_SET_GLOBAL,
               node->token.line);
    append_olo_u8_da(&compiler->bytecode.code, (olo_u8)symbol.slot);
    return true;
  }
  case ND_PRINT: {
    for (Node *argument = node->lhs; argument != NULL;
         argument = argument->next) {
      ValueType type;
      type = argument->resolved_type;
      if (!compile_node(compiler, argument)) {
        return false;
      }
      OpCode opcode;
      switch (type) {
      case VT_INT: {
        opcode = OC_PRINTI;
        break;
      }
      case VT_DEC: {
        opcode = OC_PRINTD;
        break;
      }
      case VT_SV: {
        opcode = OC_PRINTS;
        break;
      }
      case VT_BOOLEAN:
        opcode = OC_PRINTB;
        break;
      default: {
        compile_error(compiler, argument, "unsupported argument to print %d\n",
                      type);
        return false;
      }
      }
      add_opcode(&compiler->bytecode, opcode, argument->token.line);
    }
    return true;
  }
  case ND_VARIABLE: {
    const char *var_name = node->token.value.string;
    Symbol symbol;
    if (compiler_scope_get(compiler, var_name, &symbol) && !symbol.function) {
      switch (symbol.type) {
      case VT_INT:
        add_opcode(&compiler->bytecode,
                   symbol.local ? OC_GET_LOCAL : OC_GET_GLOBAL,
                   node->token.line);
        break;
      case VT_DEC:
        add_opcode(&compiler->bytecode,
                   symbol.local ? OC_GET_LOCAL : OC_GET_GLOBAL,
                   node->token.line);
        break;
      case VT_SV:
        add_opcode(&compiler->bytecode,
                   symbol.local ? OC_GET_LOCAL : OC_GET_GLOBAL,
                   node->token.line);
        break;
      case VT_BOOLEAN:
      case VT_STRUCT:
        add_opcode(&compiler->bytecode,
                   symbol.local ? OC_GET_LOCAL : OC_GET_GLOBAL,
                   node->token.line);
        break;
      default:
        compile_error(compiler, node, "unsupported type %d\n",
                      node->token.type);
        return false;
      }
      append_olo_u8_da(&compiler->bytecode.code, (olo_u8)symbol.slot);
      return true;
    } else {
      compile_error(compiler, node, "undefined variable '%s'\n", var_name);
      return false;
    }
  }
  case ND_IF: {
    if (!compile_node(compiler, node->rhs)) {
      return false;
    }

    size_t else_jump = emit_jump(compiler, OC_JZ, node->token.line);

    if (!compile_node(compiler, node->lhs)) {
      return false;
    }

    size_t end_jump = 0;
    if (node->else_branch) {
      end_jump = emit_jump(compiler, OC_JMP, node->token.line);
      patch_jump(compiler, else_jump, compiler->bytecode.code.count);

      if (!compile_node(compiler, node->else_branch)) {
        return false;
      }
      patch_jump(compiler, end_jump, compiler->bytecode.code.count);
    } else {
      patch_jump(compiler, else_jump, compiler->bytecode.code.count);
    }

    return true;
  }
  case ND_WHILE: {
    size_t loop_start = compiler->bytecode.code.count;

    if (!compile_node(compiler, node->rhs)) { // condition
      return false;
    }
    size_t exit_jump = emit_jump(compiler, OC_JZ, node->token.line);

    if (!compile_node(compiler, node->lhs)) { // body
      return false;
    }

    size_t loop_back = emit_jump(compiler, OC_JMP, node->token.line);
    patch_jump(compiler, loop_back, loop_start);
    patch_jump(compiler, exit_jump, compiler->bytecode.code.count);
    return true;
  }
  case ND_FN_DECL: {
    if (compiler->scope) {
      compile_error(compiler, node,
                    "nested function declarations are not supported\n");
      return false;
    }

    size_t parameter_count = 0;
    for (Node *parameter = node->params; parameter;
         parameter = parameter->next) {
      if (parameter_count == UINT8_MAX) {
        compile_error(compiler, node, "function has too many parameters\n");
        return false;
      }
      parameter_count++;
    }

    size_t skip_body = emit_jump(compiler, OC_JMP, node->token.line);
    size_t function_offset = compiler->bytecode.code.count;
    if (function_offset > MAX_CONSTANTS) {
      compile_error(compiler, node,
                    "function address exceeds bytecode offset limit\n");
      return false;
    }
    if (!Symbol_table_set(
            &compiler->symbol_table, node->lhs->token.value.string,
            (Symbol){.slot = function_offset,
                     .type = compiler_type_from_token(node->declared_type),
                     .function = true})) {
      compile_error(compiler, node, "could not add function '%s'\n",
                    node->lhs->token.value.string);
      return false;
    }

    CompilerScope function_scope = {0};
    init_Symbol_table(&function_scope.symbols);
    CompilerScope *previous_scope = compiler->scope;
    size_t previous_local_count = compiler->local_count;
    compiler->scope = &function_scope;
    compiler->local_count = 0;

    bool success = true;
    for (Node *parameter = node->params; parameter;
         parameter = parameter->next) {
      ValueType type = compiler_type_from_token(parameter->declared_type);
      if (type == VT_INVALID ||
          !Symbol_table_set(
              &function_scope.symbols, parameter->token.value.string,
              (Symbol){.slot = compiler->local_count,
                       .type = type,
                       .local = true})) {
        compile_error(compiler, parameter,
                      "could not add function parameter '%s'\n",
                      parameter->token.value.string);
        success = false;
        break;
      }
      compiler->local_count++;
    }
    if (success) {
      success = compile_node(compiler, node->rhs);
    }
    if (success) {
      olo_i64 nil_index =
          add_const(&compiler->bytecode, (Value){.type = VT_NIL});
      if (nil_index < 0) {
        compile_error(compiler, node, "too many constants\n");
        success = false;
      } else {
        emit_const(&compiler->bytecode, (size_t)nil_index, node->token.line);
        add_opcode(&compiler->bytecode, OC_RETURN, node->token.line);
      }
    }

    compiler->scope = previous_scope;
    compiler->local_count = previous_local_count;
    deinit_Symbol_table(&function_scope.symbols);
    if (!success) {
      return false;
    }
    patch_jump(compiler, skip_body, compiler->bytecode.code.count);
    return true;
  }
  case ND_STRUCT_DEF: {
    
  }
  default:
    compile_error(compiler, node, "unsupported node kind %d\n", node->kind);
    return false;
  }
}
