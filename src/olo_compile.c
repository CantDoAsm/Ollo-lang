#include "olo_compile.h"
#include "common.h"
#include "olo_bytecode.h"
#include "olo_ht.h"
#include "olo_lexer.h"
#include "olo_parse.h"
#include "olo_value.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
GEN_HT_IMPL(Symbol, SymbolEntry, SymbolTable)
bool init_compiler(olo_Compiler *compiler, const char *source) {
  compiler->next_slot = 0;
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

static void compile_error(olo_Compiler *compiler, const char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  fprintf(stderr, "ollo: source.olo:%zu: ", compiler->parser.lexer.line);
  vfprintf(stderr, fmt, args);
  va_end(args);
}

static bool infer_print_type(olo_Compiler *compiler, Node *node,
                             ValueType *type) {
  if (!node) {
    return false;
  }

  switch (node->kind) {
  case ND_INT:
    *type = VT_INT;
    return true;
  case ND_FLOAT:
    *type = VT_DEC;
    return true;
  case ND_VARIABLE:;
    Symbol symbol;

    if (Symbol_table_get(&compiler->symbol_table, node->token.value.string,
                         &symbol)) {
      *type = symbol.type;
      return true;
    }
    return false;

  case ND_BINARY: {
    ValueType lhs_type;
    ValueType rhs_type;
    if (!infer_print_type(compiler, node->lhs, &lhs_type) ||
        !infer_print_type(compiler, node->rhs, &rhs_type)) {
      return false;
    }

    if (node->token.type == TK_DIV || lhs_type == VT_DEC ||
        rhs_type == VT_DEC) {
      *type = VT_DEC;
      return true;
    }

    switch (node->token.type) {
    case TK_ADD:
    case TK_SUB:
    case TK_MULT:
      *type = VT_INT;
      return true;
    default:
      return false;
    }
  }

  default:
    return false;
  }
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
    }
    return true;
  case ND_INT:;
    olo_i64 index =
        add_const(&compiler->bytecode, NUM_AS_VAL(node->token.value.integer));
    if (index < 0) {
      compile_error(compiler, "too many constants\n");
      return false;
    }
    emit_const(&compiler->bytecode, (size_t)index);
    return true;
  case ND_FLOAT:
    index =
        add_const(&compiler->bytecode, DEC_AS_VAL(node->token.value.decimal));
    if (index < 0) {
      compile_error(compiler, "too many constants\n");
      return false;
    }
    emit_const(&compiler->bytecode, (size_t)index);
    return true;
  case ND_BINARY:
    if (!compile_node(compiler, node->lhs) ||
        !compile_node(compiler, node->rhs))
      return false;
    OpCode opcode;
    switch (node->token.type) {
    case TK_ADD:
      opcode = OC_ADD;
      break;
    case TK_SUB:
      opcode = OC_SUB;
      break;
    case TK_MULT:
      opcode = OC_MULT;
      break;
    case TK_DIV:
      opcode = OC_FDIV;
      break;
    default:
      compile_error(compiler, "unknown operator '%d'\n", node->token.type);
      return false;
    }
    add_opcode(&compiler->bytecode, opcode, 1);
    return true;
  case ND_VAR_DECL:;
    char *name = node->token.value.string;
    if (!compile_node(compiler, node->lhs))
      return false;
    // variables are integer-type only for now. will add type checking and sema
    // later
    ValueType declared_type;
    if (!infer_print_type(compiler, node->lhs, &declared_type)) {
      compile_error(compiler, "could not infer variable type\n");
      return false;
    }

    Symbol_table_set(&compiler->symbol_table, name,
                     (Symbol){compiler->next_slot, declared_type});
    compiler->next_slot++;
    switch (declared_type) {
    case VT_INT:
      add_opcode(&compiler->bytecode, OC_ISET_GLOBAL,
                 compiler->parser.lexer.line);
      break;
    case VT_DEC:
      add_opcode(&compiler->bytecode, OC_FSET_GLOBAL,
                 compiler->parser.lexer.line);
      break;
    default:
      compile_error(compiler, "Unsupported variable type %d", declared_type);
      return false;
    }
    append_olo_u8_da(&compiler->bytecode.code,
                     (olo_u8)(compiler->next_slot - 1));
    return true;
  case ND_PRINT:
    for (Node *argument = node->lhs; argument != NULL;
         argument = argument->next) {
      ValueType type;
      if (!infer_print_type(compiler, argument, &type)) {
        // TODO: report unprintable
        compile_error(compiler, "unprintable value");
        return false;
      }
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
      default: {
        // TODO: report unsupported argument type
        compile_error(compiler, "unsupported argument to print %d", type);
        return false;
      }
      }
      add_opcode(&compiler->bytecode, opcode, compiler->parser.lexer.line);
    }
    return true;
  case ND_VARIABLE:;
    const char *var_name = node->token.value.string;
    Symbol symbol;
    if (Symbol_table_get(&compiler->symbol_table, var_name, &symbol)) {
      switch (symbol.type) {
      case VT_INT:
        add_opcode(&compiler->bytecode, OC_IGET_GLOBAL,
                   compiler->parser.lexer.line);
        break;
      case VT_DEC:
        add_opcode(&compiler->bytecode, OC_FGET_GLOBAL,
                   compiler->parser.lexer.line);
        break;
      default:
        compile_error(compiler, "unsupported type %d", node->token.type);
        return false;
        append_olo_u8_da(&compiler->bytecode.code, (olo_u8)symbol.slot);

        return true;
      }
      return false;
    }
  }
  return false;
}
