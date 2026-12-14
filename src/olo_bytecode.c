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
void dump_bytecode(Bytecode *b){
  for (size_t i = 0; i < b->code.count; ++i) {
    printf("%zu: [%u]\n", i, b->code.items[i]);
  }
}