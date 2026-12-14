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
  append_olo_u8_da(&b->code, opcode);
  add_line(&b->lines, line);
}
olo_i64 add_const(Bytecode *b, Value value) {
  if (b->constants.count > MAX_CONSTANTS)
    return -1;

  size_t index = b->constants.count;
  append_Value_da(&b->constants, value);
  return (olo_i64)index;
}

void emit_const(Bytecode *b, size_t index) {
  append_olo_u8_da(&b->code, OC_CONST); // the opcode itself
  for (size_t i = 0; i < OFFSET_SIZE; ++i) {
    append_olo_u8_da(&b->code, (uint8_t)((index >> (i * 8)) & 0xFF));
  }
}
void add_line(Lines *l, size_t line) {
  if (line == l->last_line) {
    l->lines.items[l->lines.count - 1].occurances++;
  } else {
    append_Line_da(&l->lines, (Line){.number = line, .occurances = 1});
    l->last_line = line;
  }
}

size_t get_line(Lines *l, size_t offset) {
  size_t seen = 0;
  for (size_t i = 0; i < l->lines.count; ++i) {
    seen += l->lines.items[i].occurances;
    if (offset < seen) {
      return l->lines.items->number;
    }
  }
  return 0;
}
void dump_bytecode(Bytecode *b){
  for (size_t i = 0; i < b->code.count; ++i) {
    printf("%zu: [%u]\n", i, b->code.items[i]);
  }
}