#include "olo_compile.h"
#include "common.h"
#include "olo_bytecode.h"
#include "olo_lexer.h"
#include "olo_parse.h"
#include "olo_value.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
bool init_compiler(olo_Compiler *compiler, const char *source) {
  init_bytecode(&compiler->bytecode);
  compiler->n_symbols = 0;
  if (!init_parser(&compiler->parser, source)) {
    return false;
  }
  return true;
}
void deinit_compiler(olo_Compiler *compiler) {
  deinit_bytecode(&compiler->bytecode);
  deinit_parser(&compiler->parser);
}

static void compile_error(olo_Compiler *compiler, const char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  fprintf(stderr, "ollo: source.olo:%zu: ", compiler->parser.lexer.line);
  fprintf(stderr, fmt, args);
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
  case ND_VARIABLE:
    for (size_t i = 0; i < compiler->n_symbols; ++i) {
      if (strcmp(compiler->symbols[i].name, node->token.value.string) == 0) {
        *type = compiler->symbols[i].type;
        return true;
      }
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
    if (compiler->n_symbols >=
        sizeof(compiler->symbols) / sizeof(compiler->symbols[0])) {
      // fprintf(stderr, "compile error: too many global variables\n");
      compile_error(compiler, "too many global variables\n");
      return false;
    }
    if (!compile_node(compiler, node->lhs))
      return false;
    // variables are integer-type only for now. will add type checking and sema
    // later
    ValueType declared_type;
    if (!infer_print_type(compiler, node->lhs, &declared_type)) {
        compile_error(compiler, "could not infer variable type\n");
        return false;
    }
    compiler->symbols[compiler->n_symbols] =
        (Symbol){name, compiler->n_symbols, declared_type};
    compiler->n_symbols++;
    add_opcode(&compiler->bytecode, OC_ISET_GLOBAL,
               compiler->parser.lexer.line);
    append_olo_u8_da(&compiler->bytecode.code,
                     (olo_u8)(compiler->n_symbols - 1));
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
        return false;
      }
      }
      add_opcode(&compiler->bytecode, opcode, compiler->parser.lexer.line);
    }
    return true;
  case ND_VARIABLE:;
    const char *var_name = node->token.value.string;
    for (size_t i = 0; i < compiler->n_symbols; ++i) {
      if (strcmp(compiler->symbols[i].name, var_name) == 0) {
        add_opcode(&compiler->bytecode, OC_IGET_GLOBAL,
                   compiler->parser.lexer.line);
        append_olo_u8_da(&compiler->bytecode.code,
                         (olo_u8)compiler->symbols[i].slot);
        return true;
      }
    }
    return false;
  }

  return false;
}
