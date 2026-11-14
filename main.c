#include "bytecode.h"
#include <stdio.h>

int main(void) {

  Bytecode bytecode;
  init_bytecode(&bytecode);
  add_opcode(&bytecode, OC_EXIT, 1);
  i64 index = add_const(&bytecode, 12);
  emit_const(&bytecode, index);
  index = add_const(&bytecode, 1);
  emit_const(&bytecode, index);
  add_opcode(&bytecode, OC_RETURN, 1);
  for (size_t i = 0; i < bytecode.code.count; ++i) {
    printf("code[%zu]: %u\n", i, bytecode.code.items[i]);
  }
  puts("hello");
  return 0;
}
