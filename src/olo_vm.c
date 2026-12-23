#include "olo_vm.h"
#include "olo_bytecode.h"
#include "olo_error.h"
#include "olo_value.h"
#include <stdbool.h>
#include <math.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>

//#define STACK_TRACE
void init_vm(olo_VM *vm) {
  vm->ip = 0;
  vm->frames = NULL;
  vm->frame_count = 0;
  vm->frame_capacity = 0;
  init_bytecode(&vm->chunk);
  init_Value_da(&vm->stack);
  init_Value_da(&vm->globals);
}

void free_vm(olo_VM *vm) {
  deinit_Value_da(&vm->stack);
  deinit_bytecode(&vm->chunk);
  deinit_Value_da(&vm->globals);
  free(vm->frames);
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

static void print_bool(olo_u8 boolean) {
  puts(boolean ? "true" : "false");
}

static bool is_numeric_value(Value value) {
  return value.type == VT_INT || value.type == VT_DEC;
}

static void vm_error(olo_VM *vm, const char *format, ...) {
  va_list args;
  va_start(args, format);
  olo_vreport_error(vm->source_path, get_line(&vm->chunk.lines, vm->ip),
                    format, args);
  va_end(args);
}

ExecResult run_vm(olo_VM *vm) {

  while (vm->ip < vm->chunk.code.count) {
#ifdef STACK_TRACE

    dump_stack(vm);
    puts("\n");
#endif
    OpCode current_opcode = (OpCode)vm->chunk.code.items[vm->ip];
    switch (current_opcode) {
    case OC_TRUE:
    case OC_FALSE:
      value_push(vm, (Value){.type = VT_BOOLEAN,
                             .as.boolean = current_opcode == OC_TRUE});
      vm->ip++;
      break;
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
    case OC_PRINTB: {
      Value value = value_pop(vm);
      if (value.type != VT_BOOLEAN) {
        vm_error(vm, "boolean print requires a boolean value\n");
        return ER_RUNTIME_ERR;
      }
      print_bool(value.as.boolean);
      vm->ip++;
      break;
    }
    case OC_POP:
      if (vm->stack.count == 0) {
        vm_error(vm, "stack underflow while leaving a block\n");
        return ER_RUNTIME_ERR;
      }
      (void)value_pop(vm);
      vm->ip++;
      break;
    case OC_NOT: {
      if (vm->stack.count == 0 ||
          vm->stack.items[vm->stack.count - 1].type != VT_BOOLEAN) {
        vm_error(vm, "logical not requires a boolean value\n");
        return ER_RUNTIME_ERR;
      }
      vm->stack.items[vm->stack.count - 1].as.boolean =
          !vm->stack.items[vm->stack.count - 1].as.boolean;
      vm->ip++;
      break;
    }
    case OC_AND:
    case OC_OR:
    case OC_LESS:
    case OC_HIGHER:
    case OC_LESS_EQ:
    case OC_HIGHER_EQ:
    case OC_EQ:
    case OC_NEQ: {
      if (vm->stack.count < 2) {
        vm_error(vm, "binary operation requires two values\n");
        return ER_RUNTIME_ERR;
      }
      Value lhs = vm->stack.items[vm->stack.count - 2];
      Value rhs = vm->stack.items[vm->stack.count - 1];
      bool result;
      if (current_opcode == OC_AND || current_opcode == OC_OR) {
        if (lhs.type != VT_BOOLEAN || rhs.type != VT_BOOLEAN) {
          vm_error(vm, "logical operation requires boolean values\n");
          return ER_RUNTIME_ERR;
        }
        result = current_opcode == OC_AND
                     ? lhs.as.boolean && rhs.as.boolean
                     : lhs.as.boolean || rhs.as.boolean;
      } else if (current_opcode == OC_EQ || current_opcode == OC_NEQ) {
        if (lhs.type != rhs.type ||
            (lhs.type != VT_INT && lhs.type != VT_DEC &&
             lhs.type != VT_BOOLEAN)) {
          vm_error(vm, "equality operation requires matching values\n");
          return ER_RUNTIME_ERR;
        }
        if (lhs.type == VT_INT) {
          result = lhs.as.integer == rhs.as.integer;
        } else if (lhs.type == VT_DEC) {
          result = lhs.as.decimal == rhs.as.decimal;
        } else {
          result = lhs.as.boolean == rhs.as.boolean;
        }
        if (current_opcode == OC_NEQ) {
          result = !result;
        }
      } else {
        if (lhs.type != rhs.type || !is_numeric_value(lhs)) {
          vm_error(vm, "comparison requires matching numeric values\n");
          return ER_RUNTIME_ERR;
        }
        if (lhs.type == VT_INT) {
          switch (current_opcode) {
          case OC_LESS:
            result = lhs.as.integer < rhs.as.integer;
            break;
          case OC_HIGHER:
            result = lhs.as.integer > rhs.as.integer;
            break;
          case OC_LESS_EQ:
            result = lhs.as.integer <= rhs.as.integer;
            break;
          case OC_HIGHER_EQ:
            result = lhs.as.integer >= rhs.as.integer;
            break;
          default:
            return ER_RUNTIME_ERR;
          }
        } else {
          switch (current_opcode) {
          case OC_LESS:
            result = lhs.as.decimal < rhs.as.decimal;
            break;
          case OC_HIGHER:
            result = lhs.as.decimal > rhs.as.decimal;
            break;
          case OC_LESS_EQ:
            result = lhs.as.decimal <= rhs.as.decimal;
            break;
          case OC_HIGHER_EQ:
            result = lhs.as.decimal >= rhs.as.decimal;
            break;
          default:
            return ER_RUNTIME_ERR;
          }
        }
      }
      vm->stack.count -= 2;
      value_push(vm, (Value){.type = VT_BOOLEAN, .as.boolean = result});
      vm->ip++;
      break;
    }
    case OC_IADD: {
      Value rhs = vm->stack.items[vm->stack.count - 1];
      Value lhs = vm->stack.items[vm->stack.count - 2];
      if (lhs.type != VT_INT || rhs.type != VT_INT) {
        vm_error(vm, "integer addition requires integer operands\n");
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
        vm_error(vm, "float addition requires float operands\n");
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
        vm_error(vm, "integer-to-float conversion requires an integer\n");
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
        vm_error(vm, "float-to-integer conversion requires a float\n");
        return ER_RUNTIME_ERR;
      }
      double number = vm->stack.items[vm->stack.count - 1].as.decimal;
      double int64_upper_bound = -(double)INT64_MIN;
      if (!isfinite(number) || number < (double)INT64_MIN ||
          number >= int64_upper_bound) {
        vm_error(vm, "float-to-integer conversion is out of range\n");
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
        vm_error(vm, "subtraction requires matching numeric operands\n");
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
        vm_error(vm, "multiplication requires matching numeric operands\n");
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
        vm_error(vm, "integer division requires integer operands\n");
        return ER_RUNTIME_ERR;
      }
      if (rhs.as.integer == 0) {
        vm_error(vm, "integer division by zero\n");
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
        vm_error(vm, "floating division requires float operands\n");
        return ER_RUNTIME_ERR;
      }
      if (rhs.as.decimal == 0.0) {
        vm_error(vm, "floating division by zero\n");
        return ER_RUNTIME_ERR;
      }
      vm->stack.count -= 2;

      value_push(vm, DEC_AS_VAL(lhs.as.decimal / rhs.as.decimal));
      vm->ip++;
      break;
    }
    case OC_JMP: {
      if (vm->ip + 1 >= vm->chunk.code.count) {
        vm_error(vm, "invalid jump instruction\n");
        return ER_RUNTIME_ERR;
      }
      size_t target = read_offset(vm);
      if (target > vm->chunk.code.count) {
        vm_error(vm, "invalid jump target\n");
        return ER_RUNTIME_ERR;
      }
      vm->ip = target;
      break;
    }
    case OC_JZ:
    case OC_JNZ: {
      if (vm->ip + 1 >= vm->chunk.code.count || vm->stack.count == 0) {
        vm_error(vm, "invalid conditional jump instruction\n");
        return ER_RUNTIME_ERR;
      }
      size_t target = read_offset(vm);
      if (target > vm->chunk.code.count) {
        vm_error(vm, "invalid jump target\n");
        return ER_RUNTIME_ERR;
      }
      Value condition = value_pop(vm);
      if (condition.type != VT_BOOLEAN) {
        vm_error(vm, "conditional jump requires a boolean value\n");
        return ER_RUNTIME_ERR;
      }
      bool should_jump = current_opcode == OC_JZ
                             ? condition.as.boolean == false
                             : condition.as.boolean == true;
      if (should_jump) {
        vm->ip = target;
      }
      break;
    }
    case OC_CALL: {
      if (vm->chunk.code.count - vm->ip <= OFFSET_SIZE + 1) {
        vm_error(vm, "invalid function call instruction\n");
        return ER_RUNTIME_ERR;
      }
      size_t target = read_offset(vm);
      size_t argument_count = vm->chunk.code.items[vm->ip++];
      if (target >= vm->chunk.code.count) {
        vm_error(vm, "invalid function address %zu\n", target);
        return ER_RUNTIME_ERR;
      }
      if (argument_count > vm->stack.count) {
        vm_error(vm, "function call has fewer stack values than arguments\n");
        return ER_RUNTIME_ERR;
      }
      if (vm->frame_count == vm->frame_capacity) {
        size_t capacity = vm->frame_capacity ? vm->frame_capacity * 2 : 16;
        if (capacity < vm->frame_capacity ||
            capacity > SIZE_MAX / sizeof(*vm->frames)) {
          vm_error(vm, "function call stack capacity overflow\n");
          return ER_RUNTIME_ERR;
        }
        CallFrame *frames = realloc(vm->frames, capacity * sizeof(*frames));
        if (!frames) {
          vm_error(vm, "could not allocate function call frame\n");
          return ER_RUNTIME_ERR;
        }
        vm->frames = frames;
        vm->frame_capacity = capacity;
      }
      vm->frames[vm->frame_count++] =
          (CallFrame){.return_ip = vm->ip,
                      .base = vm->stack.count - argument_count};
      vm->ip = target;
      break;
    }
    case OC_RETURN: {
      if (vm->frame_count == 0) {
        vm_error(vm, "return instruction executed outside a function\n");
        return ER_RUNTIME_ERR;
      }
      CallFrame frame = vm->frames[vm->frame_count - 1];
      if (vm->stack.count <= frame.base) {
        vm_error(vm, "function returned without a result value\n");
        return ER_RUNTIME_ERR;
      }
      Value result = value_pop(vm);
      vm->stack.count = frame.base;
      value_push(vm, result);
      vm->frame_count--;
      vm->ip = frame.return_ip;
      break;
    }
    case OC_SET_GLOBAL: {
      if (vm->ip + 1 >= vm->chunk.code.count || vm->stack.count == 0) {
        vm_error(vm, "invalid global store instruction\n");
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
    case OC_SET_LOCAL: {
      if (vm->ip + 1 >= vm->chunk.code.count || vm->stack.count == 0) {
        vm_error(vm, "invalid local store instruction\n");
        return ER_RUNTIME_ERR;
      }
      size_t slot = vm->chunk.code.items[vm->ip + 1];
      size_t base = vm->frame_count
                        ? vm->frames[vm->frame_count - 1].base
                        : 0;
      if (slot > SIZE_MAX - base || base + slot >= vm->stack.count - 1) {
        vm_error(vm, "invalid local slot %zu\n", slot);
        return ER_RUNTIME_ERR;
      }
      vm->stack.items[base + slot] = value_pop(vm);
      vm->ip += 2;
      break;
    }
    case OC_GET_GLOBAL: {
      if (vm->ip + 1 >= vm->chunk.code.count) {
        vm_error(vm, "invalid global load instruction\n");
        return ER_RUNTIME_ERR;
      }
      size_t slot = vm->chunk.code.items[vm->ip + 1];
      if (slot >= vm->globals.count) {
        vm_error(vm, "invalid global slot %zu\n", slot);
        return ER_RUNTIME_ERR;
      }
      value_push(vm, vm->globals.items[slot]);
      vm->ip += 2;
      break;
    }
    case OC_GET_LOCAL: {
      if (vm->ip + 1 >= vm->chunk.code.count) {
        vm_error(vm, "invalid local load instruction\n");
        return ER_RUNTIME_ERR;
      }
      size_t slot = vm->chunk.code.items[vm->ip + 1];
      size_t base = vm->frame_count
                        ? vm->frames[vm->frame_count - 1].base
                        : 0;
      if (slot > SIZE_MAX - base || base + slot >= vm->stack.count) {
        vm_error(vm, "invalid local slot %zu\n", slot);
        return ER_RUNTIME_ERR;
      }
      value_push(vm, vm->stack.items[base + slot]);
      vm->ip += 2;
      break;
    }
    default:
      vm_error(vm, "illegal instruction %d\n", current_opcode);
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
    case VT_SV:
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
