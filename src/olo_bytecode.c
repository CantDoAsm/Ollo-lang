#include "olo_bytecode.h"
#include <stdio.h>


GEN_DA_IMPL(olo_u8, OpCodeArray)
GEN_DA_IMPL(Line, LineArray)
GEN_DA_IMPL(Value, ValueArray)

void init_bytecode(Bytecode *b) {
  init_Value_da(&b->constants);
  init_Line_da(&b->lines.lines);
  init_olo_u8_da(&b->code);
  b->str_literals = (Arena){0};
}
void deinit_bytecode(Bytecode *b) {
  deinit_Value_da(&b->constants);
  deinit_Line_da(&b->lines.lines);
  deinit_olo_u8_da(&b->code);
  arena_free(&b->str_literals);
}
void add_opcode(Bytecode *b, OpCode opcode, size_t line) {
  add_line(&b->lines, b->code.count, line);
  append_olo_u8_da(&b->code, opcode);
}
olo_i64 add_const(Bytecode *b, Value value) {
  if (b->constants.count > MAX_CONSTANTS)
    return -1;

  size_t index = b->constants.count;
  append_Value_da(&b->constants, value);
  return (olo_i64)index;
}

void emit_const(Bytecode *b, size_t index, size_t line) {
  add_line(&b->lines, b->code.count, line);
  append_olo_u8_da(&b->code, OC_CONST); // the opcode itself
  for (size_t i = 0; i < OFFSET_SIZE; ++i) {
    append_olo_u8_da(&b->code, (uint8_t)((index >> (i * 8)) & 0xFF));
  }
}
void add_line(Lines *l, size_t offset, size_t line) {
  append_Line_da(&l->lines, (Line){.offset = offset, .number = line});
}

size_t get_line(Lines *l, size_t offset) {
  size_t line = 0;
  for (size_t i = 0; i < l->lines.count; ++i) {
    if (l->lines.items[i].offset > offset) {
      break;
    }
    line = l->lines.items[i].number;
  }
  return line;
}
static const char *opcode_name(OpCode opcode) {
  switch (opcode) {
  case OC_FALSE: return "FALSE";
  case OC_TRUE: return "TRUE";
  case OC_PRINTI: return "PRINTI";
  case OC_PRINTD: return "PRINTD";
  case OC_PRINTS: return "PRINTS";
  case OC_PRINTB: return "PRINTB";
  case OC_EXIT: return "EXIT";
  case OC_CONST: return "CONST";
  case OC_PUSH: return "PUSH";
  case OC_POP: return "POP";
  case OC_SWP: return "SWP";
  case OC_DUP: return "DUP";
  case OC_AND: return "AND";
  case OC_OR: return "OR";
  case OC_NOT: return "NOT";
  case OC_IADD: return "IADD";
  case OC_FADD: return "FADD";
  case OC_I2F: return "I2F";
  case OC_F2I: return "F2I";
  case OC_SUB: return "SUB";
  case OC_IDIV: return "IDIV";
  case OC_FDIV: return "FDIV";
  case OC_MULT: return "MULT";
  case OC_LESS: return "LESS";
  case OC_HIGHER: return "HIGHER";
  case OC_EQ: return "EQ";
  case OC_NEQ: return "NEQ";
  case OC_NEG: return "NEG";
  case OC_LESS_EQ: return "LESS_EQ";
  case OC_HIGHER_EQ: return "HIGHER_EQ";
  case OC_GET_GLOBAL: return "GET_GLOBAL";
  case OC_SET_GLOBAL: return "SET_GLOBAL";
  case OC_JMP: return "JMP";
  case OC_JZ: return "JZ";
  case OC_JNZ: return "JNZ";
  case OC_CALL: return "CALL";
  case OC_RETURN: return "RETURN";
  case OC_GET_LOCAL: return "GET_LOCAL";
  case OC_SET_LOCAL: return "SET_LOCAL";
  case OC_STRUCT: return "STRUCT";
  case OC_GET_FIELD: return "GET_FIELD";
  case OC_SET_FIELD: return "SET_FIELD";
  default: return "UNKNOWN";
  }
}

static size_t instruction_operand_size(OpCode opcode) {
  switch (opcode) {
  case OC_CONST:
  case OC_JMP:
  case OC_JZ:
  case OC_JNZ:
    return OFFSET_SIZE;
  case OC_CALL:
    return OFFSET_SIZE + 1;
  case OC_GET_GLOBAL:
  case OC_SET_GLOBAL:
  case OC_GET_LOCAL:
  case OC_SET_LOCAL:
  case OC_STRUCT:
  case OC_GET_FIELD:
  case OC_SET_FIELD:
    return 1;
  default:
    return 0;
  }
}

void dump_bytecode(Bytecode *b) {
  printf("Bytecode (%zu bytes):\n", b->code.count);
  size_t offset = 0;
  while (offset < b->code.count) {
    OpCode opcode = (OpCode)b->code.items[offset];
    size_t operand_size = instruction_operand_size(opcode);
    size_t line = get_line(&b->lines, offset);
    printf("%04zu  line %-4zu %-12s", offset, line, opcode_name(opcode));

    if (operand_size > b->code.count - offset - 1) {
      puts(" <truncated operands>");
      break;
    }
    if (operand_size >= OFFSET_SIZE) {
      size_t value = 0;
      for (size_t i = 0; i < OFFSET_SIZE; ++i) {
        value |= (size_t)b->code.items[offset + 1 + i] << (i * 8);
      }
      printf(" %zu", value);
      if (opcode == OC_CALL) {
        printf(" argc=%u", b->code.items[offset + 1 + OFFSET_SIZE]);
      }
    } else if (operand_size == 1) {
      printf(" %u", b->code.items[offset + 1]);
    }
    putchar('\n');
    offset += 1 + operand_size;
  }
}