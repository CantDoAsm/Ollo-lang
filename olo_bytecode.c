#include "olo_bytecode.h"

GEN_DA_IMPL(u8, OpCode)
GEN_DA_IMPL(Line, Line)
GEN_DA_IMPL(Value, Value)
// how many bytes does a constant index take up in the bytecode?
void init_bytecode(Bytecode *b) {
  init_Value_da(&b->constants);
  init_Line_da(&b->lines.lines);
  init_u8_da(&b->code);
}
void deinit_bytecode(Bytecode *b) {
  deinit_Value_da(&b->constants);
  deinit_Line_da(&b->lines.lines);
  deinit_u8_da(&b->code);
}
void add_opcode(Bytecode *b, OpCode opcode, size_t line) {
  append_u8_da(&b->code, opcode);
  add_line(&b->lines, line);
}
i64 add_const(Bytecode *b, Value value) {
  if (b->constants.count > MAX_CONSTANTS)
    return -1;

  size_t index = b->constants.count;
  append_Value_da(&b->constants, value);
  return (i64)index;
}

void emit_const(Bytecode *b, size_t index) {
  append_u8_da(&b->code, OC_CONST); // the opcode itself
  for (size_t i = 0; i < OFFSET_SIZE; ++i) {
    append_u8_da(&b->code, (uint8_t)((index >> (i * 8)) & 0xFF));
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
