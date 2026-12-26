#include "olo_vm.h"
#include "olo_bytecode.h"
#include "olo_error.h"
#include "olo_value.h"
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INIT_STACK_SIZE (1024 * 1024)
#define FRAMES_MAX (64 * 1024) /* maximum call depth */
#define FRAME_HEADROOM 1024    /* most stack slots one function may need */
// #define STACK_TRACE

void init_vm(olo_VM *vm) {
  vm->ip = NULL;
  vm->frame_count = 0;
  vm->frame_capacity = FRAMES_MAX;
  vm->frames = malloc(sizeof(*vm->frames) * FRAMES_MAX);
  init_bytecode(&vm->chunk);
  init_Value_da(&vm->stack);
  init_Value_da(&vm->globals);
  vm->struct_arena = (Arena){0};
  vm->stack.items =
      realloc(vm->stack.items, sizeof(*vm->stack.items) * INIT_STACK_SIZE);
  if (!vm->frames || !vm->stack.items) {
    fprintf(stderr, "out of memory while initializing the VM\n");
    exit(1);
  }
  vm->stack.capacity = INIT_STACK_SIZE;
}

void free_vm(olo_VM *vm) {
  deinit_Value_da(&vm->stack);
  deinit_bytecode(&vm->chunk);
  deinit_Value_da(&vm->globals);
  arena_free(&vm->struct_arena);
  free(vm->frames);
}

#if defined(_MSC_VER)
    #define FORCE_INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
    #define FORCE_INLINE inline __attribute__((__always_inline__))
#else
    #define FORCE_INLINE inline  // fallback: just a hint
#endif

FORCE_INLINE static size_t read_offset(const olo_u8 **ip) {
  const olo_u8 *p = *ip + 1;
  size_t v = 0;
  for (size_t i = 0; i < OFFSET_SIZE; ++i)
    v |= (size_t)p[i] << (i * 8); // little-endian, matches the emitter
  *ip += OFFSET_SIZE + 1;
  return v;
}

static size_t instruction_offset(const olo_VM *vm) {
  if (!vm->ip || !vm->chunk.code.items) {
    return 0;
  }
  return (size_t)(vm->ip - vm->chunk.code.items);
}

static void print_int(olo_i64 integer) { printf("%ld", integer); }
static void print_dec(double decimal) { printf("%f", decimal); }
static void print_str(olo_StringView sv) {
  printf("%.*s", (int)sv.len, sv.str);
}
static void print_bool(olo_u8 boolean) { puts(boolean ? "true" : "false"); }

static void vm_error(olo_VM *vm, const char *format, ...) {
  va_list args;
  va_start(args, format);
  olo_vreport_error(vm->source_path,
                    get_line(&vm->chunk.lines, instruction_offset(vm)), format,
                    args);
  va_end(args);
}

/* write the cached registers back into the VM */
#define SYNC()                                                                 \
  do {                                                                         \
    vm->ip = ip;                                                               \
    vm->stack.count = (size_t)(sp - stack);                                    \
  } while (0)

#define FAIL(...)                                                              \
  do {                                                                         \
    SYNC();                                                                    \
    vm_error(vm, __VA_ARGS__);                                                 \
    return ER_RUNTIME_ERR;                                                     \
  } while (0)

#define BOOL_VAL(b) ((Value){.type = VT_BOOLEAN, .as.boolean = (b)})

/* int or float: these branches go away once the compiler emits typed opcodes */
#define ARITH(op)                                                              \
  do {                                                                         \
    if (sp[-2].type == VT_INT)                                                 \
      sp[-2].as.integer = sp[-2].as.integer op sp[-1].as.integer;              \
    else                                                                       \
      sp[-2].as.decimal = sp[-2].as.decimal op sp[-1].as.decimal;              \
    sp--;                                                                      \
    ip++;                                                                      \
  } while (0)

#define COMPARE(op)                                                            \
  do {                                                                         \
    bool r = sp[-2].type == VT_INT ? sp[-2].as.integer op sp[-1].as.integer    \
                                   : sp[-2].as.decimal op sp[-1].as.decimal;   \
    sp[-2] = BOOL_VAL(r);                                                      \
    sp--;                                                                      \
    ip++;                                                                      \
  } while (0)

#define EQUALITY(op)                                                           \
  do {                                                                         \
    bool r;                                                                    \
    if (sp[-2].type == VT_INT)                                                 \
      r = sp[-2].as.integer op sp[-1].as.integer;                              \
    else if (sp[-2].type == VT_DEC)                                            \
      r = sp[-2].as.decimal op sp[-1].as.decimal;                              \
    else                                                                       \
      r = sp[-2].as.boolean op sp[-1].as.boolean;                              \
    sp[-2] = BOOL_VAL(r);                                                      \
    sp--;                                                                      \
    ip++;                                                                      \
  } while (0)

// Assumes the bytecode is trusted
ExecResult run_vm(olo_VM *vm) {
  if (vm->chunk.code.count == 0) {
    return ER_NO_ERR;
  }

  const olo_u8 *const code_start = vm->chunk.code.items;
  const olo_u8 *const code_end = code_start + vm->chunk.code.count;
  const Value *const constants = vm->chunk.constants.items;
  CallFrame *const frames = vm->frames;

  Value *const stack = vm->stack.items;
  Value *const stack_end = stack + vm->stack.capacity;

  const olo_u8 *ip = vm->ip ? vm->ip : code_start;
  Value *sp = stack + vm->stack.count;
  Value *base = stack;
  size_t frame_count = vm->frame_count;

  while (ip < code_end) {
#ifdef STACK_TRACE
    SYNC();
    dump_stack(vm);
    puts("\n");
#endif
    switch ((OpCode)*ip) {
    case OC_TRUE:
      *sp++ = BOOL_VAL(true);
      ip++;
      break;
    case OC_FALSE:
      *sp++ = BOOL_VAL(false);
      ip++;
      break;
    case OC_CONST:
      *sp++ = constants[read_offset(&ip)];
      break;
    case OC_POP:
      sp--;
      ip++;
      break;

    case OC_STRUCT: {
      size_t field_count = ip[1];
      if (field_count > (size_t)(sp - stack) ||
          (field_count > 0 && sp - field_count < stack))
        FAIL("invalid struct field stack state\n");
      OlloStruct *structure = arena_alloc(
          &vm->struct_arena,
          sizeof(*structure) + field_count * sizeof(*structure->fields));
      if (!structure)
        FAIL("out of memory while allocating struct\n");
      structure->field_count = field_count;
      if (field_count) {
        memcpy(structure->fields, sp - field_count,
               field_count * sizeof(*structure->fields));
        sp -= field_count;
      }
      *sp++ = (Value){.type = VT_STRUCT, .as.structure = structure};
      ip += 2;
      break;
    }

    case OC_GET_FIELD: {
      size_t field_offset = ip[1];
      if (sp[-1].type != VT_STRUCT || !sp[-1].as.structure)
        FAIL("member access requires a struct value\n");
      OlloStruct *structure = sp[-1].as.structure;
      if (field_offset >= structure->field_count)
        FAIL("invalid struct field offset %zu\n", field_offset);
      sp[-1] = structure->fields[field_offset];
      ip += 2;
      break;
    }

    case OC_SET_FIELD: {
      size_t field_offset = ip[1];
      if (sp - stack < 2)
        FAIL("invalid struct field assignment stack state\n");
      Value owner = sp[-2];
      if (owner.type != VT_STRUCT || !owner.as.structure)
        FAIL("member assignment requires a struct value\n");
      if (field_offset >= owner.as.structure->field_count)
        FAIL("invalid struct field offset %zu\n", field_offset);
      owner.as.structure->fields[field_offset] = sp[-1];
      sp -= 2;
      ip += 2;
      break;
    }

    case OC_GET_LOCAL:
      *sp++ = base[ip[1]];
      ip += 2;
      break;
    case OC_SET_LOCAL:
      base[ip[1]] = *--sp;
      ip += 2;
      break;
    case OC_GET_GLOBAL: {
      size_t slot = ip[1];
      if (slot >= vm->globals.count)
        FAIL("invalid global slot %zu\n", slot);
      *sp++ = vm->globals.items[slot];
      ip += 2;
      break;
    }
    case OC_SET_GLOBAL: {
      size_t slot = ip[1];
      while (vm->globals.count <= slot) {
        append_Value_da(&vm->globals, (Value){.type = VT_NIL});
      }
      vm->globals.items[slot] = *--sp;
      ip += 2;
      break;
    }

    case OC_IADD:
      sp[-2].as.integer += sp[-1].as.integer;
      sp--;
      ip++;
      break;
    case OC_FADD:
      sp[-2].as.decimal += sp[-1].as.decimal;
      sp--;
      ip++;
      break;
    case OC_SUB:
      ARITH(-);
      break;
    case OC_MULT:
      ARITH(*);
      break;
    case OC_IDIV: {
      olo_i64 rhs = sp[-1].as.integer;
      if (rhs == 0)
        FAIL("integer division by zero\n");
      if (rhs == -1 && sp[-2].as.integer == INT64_MIN)
        FAIL("integer division overflow\n");
      sp[-2].as.integer /= rhs;
      sp--;
      ip++;
      break;
    }
    case OC_FDIV:
      if (sp[-1].as.decimal == 0.0)
        FAIL("floating division by zero\n");
      sp[-2].as.decimal /= sp[-1].as.decimal;
      sp--;
      ip++;
      break;

    case OC_I2F:
      sp[-1] = DEC_AS_VAL((double)sp[-1].as.integer);
      ip++;
      break;
    case OC_F2I: {
      double number = sp[-1].as.decimal;
      if (!isfinite(number) || number < (double)INT64_MIN ||
          number >= -(double)INT64_MIN)
        FAIL("float-to-integer conversion is out of range\n");
      sp[-1] = NUM_AS_VAL((olo_i64)number);
      ip++;
      break;
    }

    case OC_LESS:
      COMPARE(<);
      break;
    case OC_HIGHER:
      COMPARE(>);
      break;
    case OC_LESS_EQ:
      COMPARE(<=);
      break;
    case OC_HIGHER_EQ:
      COMPARE(>=);
      break;
    case OC_EQ:
      EQUALITY(==);
      break;
    case OC_NEQ:
      EQUALITY(!=);
      break;
    case OC_AND:
      sp[-2].as.boolean = sp[-2].as.boolean && sp[-1].as.boolean;
      sp--;
      ip++;
      break;
    case OC_OR:
      sp[-2].as.boolean = sp[-2].as.boolean || sp[-1].as.boolean;
      sp--;
      ip++;
      break;
    case OC_NOT:
      sp[-1].as.boolean = !sp[-1].as.boolean;
      ip++;
      break;

    case OC_JMP:
      ip = code_start + read_offset(&ip);
      break;
    case OC_JZ: {
      size_t target = read_offset(&ip);
      if (!(--sp)->as.boolean)
        ip = code_start + target;
      break;
    }
    case OC_JNZ: {
      size_t target = read_offset(&ip);
      if ((--sp)->as.boolean)
        ip = code_start + target;
      break;
    }

    case OC_CALL: {
      if (frame_count == FRAMES_MAX || stack_end - sp < FRAME_HEADROOM)
        FAIL("stack overflow\n");
      size_t target = read_offset(&ip);
      size_t argc = *ip++;
      base = sp - argc;
      frames[frame_count++] =
          (CallFrame){.return_ip = ip, .base = (size_t)(base - stack)};
      ip = code_start + target;
      break;
    }
    case OC_RETURN: {
      if (frame_count == 0)
        FAIL("return instruction executed outside a function\n");
      Value result = sp[-1];
      sp = base;
      *sp++ = result;
      ip = frames[--frame_count].return_ip;
      base = stack + (frame_count ? frames[frame_count - 1].base : 0);
      break;
    }

    case OC_PRINTI:
      print_int((--sp)->as.integer);
      ip++;
      break;
    case OC_PRINTD:
      print_dec((--sp)->as.decimal);
      ip++;
      break;
    case OC_PRINTS:
      print_str((--sp)->as.sv);
      ip++;
      break;
    case OC_PRINTB:
      print_bool((--sp)->as.boolean);
      ip++;
      break;

    case OC_EXIT:
      SYNC();
      vm->frame_count = frame_count;
      return ER_NO_ERR;

    default:
      FAIL("illegal instruction %d\n", *ip);
    }
  }
  SYNC();
  vm->frame_count = frame_count;
  return ER_NO_ERR;
}

void value_push(olo_VM *vm, Value item) { append_Value_da(&vm->stack, item); }

Value value_pop(olo_VM *vm) { return vm->stack.items[--vm->stack.count]; }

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
    case VT_STRUCT:
      printf("[struct][%zu fields]", current_value.as.structure
                                         ? current_value.as.structure->field_count
                                         : 0);
      break;
  case VT_INVALID:
      printf("[invalid]");
      break;
    }
    puts("");
  }
}
