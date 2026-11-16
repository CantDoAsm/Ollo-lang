#include "olo_bytecode.h"
#include "olo_value.h"
#include "olo_vm.h"
#include <stdio.h>
#include <assert.h>
int main(void) {
  Value hello_world =   CSTR_AS_VAL("hello world!");
 // pedantic assurance that the types are exact-width
  assert(sizeof(double) == 8 && "Arcitechure does not support 64-bit width floats aborting");
  olo_VM vm;
  init_vm(&vm);
  olo_i64 index = add_const(&vm.chunk, NUM_AS_VAL(12));
  emit_const(&vm.chunk, index);
  index = add_const(&vm.chunk, NUM_AS_VAL(1));
  emit_const(&vm.chunk, index);
  add_opcode(&vm.chunk, OC_ADD, 1);
  add_opcode(&vm.chunk, OC_EXIT, 3);
  ExecResult result = run_vm(&vm);
  printf("exec result: %s", result == 0? "ok" : "bad");
  puts("hello"); // the immortal first hello world line
  return 0;
}
