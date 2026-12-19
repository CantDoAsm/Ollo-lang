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
GEN_HT_IMPL(Symbol, SymbolEntry, SymbolTable)
bool init_compiler(olo_Compiler *compiler, const char *source) {
  compiler->next_slot = 0;
  compiler->local_count = 0;
  compiler->scope = NULL;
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
         kind == ND_CAST || kind == ND_VARIABLE;
}

bool compile_node(olo_Compiler *compiler, Node *node) {
  if (node == NULL)
    return false;
  switch (node->kind) {
  case ND_PROGRAM:
    for (Node *statement = node->lhs; statement != NULL;
         statement = statement->next) {
      if (!compile_node(compiler, statement)) {
        return false;
      }
      if (node_produces_value(statement->kind)) {
        add_opcode(&compiler->bytecode, OC_POP, statement->token.line);
      }
    }
    return true;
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
              (Symbol){compiler->local_count, declared_type, true})) {
        compile_error(compiler, node, "could not add local variable '%s'\n",
                      name);
        return false;
      }
      compiler->local_count++;
      compiler->scope->local_count++;
      return true;
    }
    if (compiler->next_slot > UINT8_MAX) {
      compile_error(compiler, node, "too many global variables\n");
      return false;
    }
    if (!Symbol_table_set(
            &compiler->symbol_table, name,
            (Symbol){compiler->next_slot, declared_type, false})) {
      compile_error(compiler, node, "could not add global variable '%s'\n",
                    name);
      return false;
    }
    add_opcode(&compiler->bytecode, OC_SET_GLOBAL, node->token.line);
    append_olo_u8_da(&compiler->bytecode.code, (olo_u8)compiler->next_slot);
    compiler->next_slot++;
    return true;
  }
  case ND_ASSIGN: {
    Symbol symbol;
    const char *name = node->token.value.string;
    if (!compiler_scope_get(compiler, name, &symbol)) {
      compile_error(compiler, node, "undefined variable '%s'\n", name);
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
    if (compiler_scope_get(compiler, var_name, &symbol)) {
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
  default:
    compile_error(compiler, node, "unsupported node kind %d\n", node->kind);
    return false;
  }
}
