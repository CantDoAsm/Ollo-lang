#include "olo_vm.h"
#include "olo_bytecode.h"
#include "olo_value.h"
#include <stdbool.h>
#include <math.h>
#include <stdio.h>

#define STACK_TRACE
void init_vm(olo_VM *vm) {
  vm->ip = 0;
  init_bytecode(&vm->chunk);
  init_Value_da(&vm->stack);
  init_Value_da(&vm->globals);
}

void free_vm(olo_VM *vm) {
  deinit_Value_da(&vm->stack);
  deinit_bytecode(&vm->chunk);
  deinit_Value_da(&vm->globals);
}
static size_t read_offset(olo_VM *vm) {
  const olo_u8 *p = &vm->chunk.code.items[vm->ip + 1];
  size_t v = 0;
  for (size_t i = 0; i < OFFSET_SIZE; ++i)
    v |= (size_t)p[i] << (i * 8); // little-endian, matches the emitter
  vm->ip += OFFSET_SIZE + 1;
  return v;
}

static void print_int(olo_i64 integer) { printf("%ld\n", integer); }
static void print_dec(double decimal) { printf("%f\n", decimal); }
static void print_str(olo_StringView sv) {
  printf("%.*s\n", (int)sv.len, sv.str);
}

static bool is_numeric_value(Value value) {
  return value.type == VT_INT || value.type == VT_DEC;
}

ExecResult run_vm(olo_VM *vm) {

  while (vm->ip < vm->chunk.code.count) {
#ifdef STACK_TRACE

    dump_stack(vm);
    puts("\n");
#endif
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
    case OC_PRINTD:
      print_dec(value_pop(vm).as.decimal);
      vm->ip++;
      break;
    case OC_PRINTI:
      (void)vm;
      print_int(value_pop(vm).as.integer);
      vm->ip++;
      break;
    case OC_PRINTS:
      print_str(value_pop(vm).as.sv);
      vm->ip++;
      break;
    case OC_IADD: {
      Value rhs = vm->stack.items[vm->stack.count - 1];
      Value lhs = vm->stack.items[vm->stack.count - 2];
      if (lhs.type != VT_INT || rhs.type != VT_INT) {
        fprintf(stderr, "integer addition requires integer operands\n");
        return ER_RUNTIME_ERR;
      }
      vm->stack.count -= 2;
      value_push(vm, NUM_AS_VAL(lhs.as.integer + rhs.as.integer));
      vm->ip++;
      break;
    }
    case OC_FADD: {
      Value rhs = vm->stack.items[vm->stack.count - 1];
      Value lhs = vm->stack.items[vm->stack.count - 2];
      if (lhs.type != VT_DEC || rhs.type != VT_DEC) {
        fprintf(stderr, "float addition requires float operands\n");
        return ER_RUNTIME_ERR;
      }
      vm->stack.count -= 2;
      value_push(vm, DEC_AS_VAL(lhs.as.decimal + rhs.as.decimal));
      vm->ip++;
      break;
    }
    case OC_I2F: {
      if (vm->stack.count == 0 ||
          vm->stack.items[vm->stack.count - 1].type != VT_INT) {
        fprintf(stderr, "integer-to-float conversion requires an integer\n");
        return ER_RUNTIME_ERR;
      }
      Value value = value_pop(vm);
      value_push(vm, DEC_AS_VAL((double)value.as.integer));
      vm->ip++;
      break;
    }
    case OC_F2I: {
      if (vm->stack.count == 0 ||
          vm->stack.items[vm->stack.count - 1].type != VT_DEC) {
        fprintf(stderr, "float-to-integer conversion requires a float\n");
        return ER_RUNTIME_ERR;
      }
      double number = vm->stack.items[vm->stack.count - 1].as.decimal;
      double int64_upper_bound = -(double)INT64_MIN;
      if (!isfinite(number) || number < (double)INT64_MIN ||
          number >= int64_upper_bound) {
        fprintf(stderr, "float-to-integer conversion is out of range\n");
        return ER_RUNTIME_ERR;
      }
      (void)value_pop(vm);
      value_push(vm, NUM_AS_VAL((olo_i64)number));
      vm->ip++;
      break;
    }
    case OC_SUB: {
      Value rhs = vm->stack.items[vm->stack.count - 1];
      Value lhs = vm->stack.items[vm->stack.count - 2];
      if (lhs.type != rhs.type || !is_numeric_value(lhs)) {
        fprintf(stderr, "subtraction requires matching numeric operands\n");
        return ER_RUNTIME_ERR;
      }
      vm->stack.count -= 2;
      if (lhs.type == VT_DEC) {
        value_push(vm, DEC_AS_VAL(lhs.as.decimal - rhs.as.decimal));
      } else {
        value_push(vm, NUM_AS_VAL(lhs.as.integer - rhs.as.integer));
      }
      vm->ip++;
      break;
    }
    case OC_MULT: {
      Value rhs = vm->stack.items[vm->stack.count - 1];
      Value lhs = vm->stack.items[vm->stack.count - 2];
      if (lhs.type != rhs.type || !is_numeric_value(lhs)) {
        fprintf(stderr, "multiplication requires matching numeric operands\n");
        return ER_RUNTIME_ERR;
      }
      vm->stack.count -= 2;
      if (lhs.type == VT_DEC) {
        value_push(vm, DEC_AS_VAL(lhs.as.decimal * rhs.as.decimal));
      } else {
        value_push(vm, NUM_AS_VAL(lhs.as.integer * rhs.as.integer));
      }
      vm->ip++;
      break;
    }
    case OC_IDIV: {
      Value rhs = vm->stack.items[vm->stack.count - 1];
      Value lhs = vm->stack.items[vm->stack.count - 2];
      if (lhs.type != VT_INT || rhs.type != VT_INT) {
        fprintf(stderr, "integer division requires integer operands\n");
        return ER_RUNTIME_ERR;
      }
      if (rhs.as.integer == 0) {
        fprintf(stderr, "integer division by zero\n");
        return ER_RUNTIME_ERR;
      }
      vm->stack.count -= 2;

      value_push(vm, NUM_AS_VAL(lhs.as.integer / rhs.as.integer));
      vm->ip++;
      break;
    }
    case OC_FDIV: {
      Value rhs = vm->stack.items[vm->stack.count - 1];
      Value lhs = vm->stack.items[vm->stack.count - 2];
      if (lhs.type != VT_DEC || rhs.type != VT_DEC) {
        fprintf(stderr, "floating division requires float operands\n");
        return ER_RUNTIME_ERR;
      }
      if (rhs.as.decimal == 0.0) {
        fprintf(stderr, "floating division by zero\n");
        return ER_RUNTIME_ERR;
      }
      vm->stack.count -= 2;

      value_push(vm, DEC_AS_VAL(lhs.as.decimal / rhs.as.decimal));
      vm->ip++;
      break;
    }
    case OC_ISET_GLOBAL: {
      if (vm->ip + 1 >= vm->chunk.code.count || vm->stack.count == 0) {
        fprintf(stderr, "invalid global store instruction\n");
        return ER_RUNTIME_ERR;
      }
      size_t slot = vm->chunk.code.items[vm->ip + 1];
      while (vm->globals.count <= slot) {
        append_Value_da(&vm->globals, (Value){.type = VT_NIL});
      }
      vm->globals.items[slot] = value_pop(vm);
      vm->ip += 2;
      break;
    }
    case OC_IGET_GLOBAL: {
      if (vm->ip + 1 >= vm->chunk.code.count) {
        fprintf(stderr, "invalid global load instruction\n");
        return ER_RUNTIME_ERR;
      }
      size_t slot = vm->chunk.code.items[vm->ip + 1];
      if (slot >= vm->globals.count) {
        fprintf(stderr, "invalid global slot %zu\n", slot);
        return ER_RUNTIME_ERR;
      }
      value_push(vm, vm->globals.items[slot]);
      vm->ip += 2;
      break;
    }
    case OC_FSET_GLOBAL: {
      if (vm->ip + 1 >= vm->chunk.code.count || vm->stack.count == 0) {
        fprintf(stderr, "invalid global store instruction\n");
        return ER_RUNTIME_ERR;
      }
      size_t slot = vm->chunk.code.items[vm->ip + 1];
      while (vm->globals.count <= slot) {
        append_Value_da(&vm->globals, (Value){.type = VT_NIL});
      }
      vm->globals.items[slot] = value_pop(vm);
      vm->ip += 2;
      break;
    }
    case OC_FGET_GLOBAL: {
      if (vm->ip + 1 >= vm->chunk.code.count) {
        fprintf(stderr, "invalid global load instruction\n");
        return ER_RUNTIME_ERR;
      }
      size_t slot = vm->chunk.code.items[vm->ip + 1];
      if (slot >= vm->globals.count) {
        fprintf(stderr, "invalid global slot %zu\n", slot);
        return ER_RUNTIME_ERR;
      }
      value_push(vm, vm->globals.items[slot]);
      vm->ip += 2;
      break;
    }
    default:
      fprintf(stderr, "Illegal Instruction %d!\n", current_opcode);
      return ER_RUNTIME_ERR;
    }
  }
  return ER_NO_ERR;
}

void value_push(olo_VM *vm, Value item) { append_Value_da(&vm->stack, item); }
Value value_pop(olo_VM *vm) {
  if (vm->stack.count == 0) {
    // TODO: report stack underflow
  }
  return vm->stack.items[--vm->stack.count];
}

void dump_stack(const olo_VM *vm) {
  if (vm->stack.count == 0) {
    printf("[empty]\n");
  }
  for (size_t i = 0; i < vm->stack.count; ++i) {
    Value current_value = vm->stack.items[i];
    switch (current_value.type) {
    case VT_INT:
      printf("[int][%ld]", current_value.as.integer);
      break;
    case VT_DEC:
      printf("[dec][%f]", current_value.as.decimal);
      break;
    case VT_BOOLEAN:
      printf("[bool][%s]", current_value.as.boolean ? "true" : "false");
      break;
    case VT_STR:
      printf("[str][%s]", current_value.as.string.items);
      break;
    case VT_STR_VIEW:
      printf("[sv][%s]", current_value.as.sv.str);
      break;
    case VT_NIL:
      printf("[nil]");
      break;
    case VT_INVALID:
      printf("[invalid]");
      break;
    }
    puts("");
  }
}
