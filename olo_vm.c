#include "olo_vm.h"
#include "olo_bytecode.h"
#include <stdio.h>

GEN_DA_IMPL(Value, Value)
void init_vm(olo_VM *vm) {
  vm->ip = 0;
  init_bytecode(&vm->chunk);
  init_Value_da(&vm->stack);
}

static size_t read_offset(olo_VM *vm) {
  const u8 *p = &vm->chunk.code.items[vm->ip];
  size_t v = 0;
  for (size_t i = 0; i < OFFSET_SIZE; ++i)
    v |= (size_t)p[i] << (i * 8); // little-endian, matches the emitter
  vm->ip += OFFSET_SIZE;
  return v;
}
ExecResult run_vm(olo_VM *vm) {
  while (vm->ip < vm->chunk.code.count) {
    OpCode current_opcode = (OpCode)vm->chunk.code.items[vm->ip];
    switch (current_opcode) {
    case OC_CONST: {
      size_t idx = read_offset(vm);
      value_push(vm, vm->chunk.constants.items[idx]);
      break;
    }
    case OC_EXIT: {
      return ER_NO_ERR;
      break;
    }
    default:
      fprintf(stderr, "Illegal Instruction!\n");
      return ER_RUNTIME_ERR;
    }
  }
  return ER_NO_ERR;
}

void free_vm(olo_VM *vm) {
  deinit_Value_da(&vm->stack);
  deinit_bytecode(&vm->chunk);
}
void value_push(olo_VM *vm, Value item) { append_Value_da(&vm->stack, item); }
Value value_pop(olo_VM *vm) {
  if (vm->stack.count == 0) {
    // TODO: report stack underflow
  }
  return vm->stack.items[--vm->stack.count];
}
