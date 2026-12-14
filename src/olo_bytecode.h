#ifndef BYTECODE_H
#define BYTECODE_H
#include "common.h"
#include "olo_da.h"
#include "arena.h"
#include "olo_value.h"
// how many bytes does a constant index take up in the bytecode?
#define OFFSET_SIZE 3                                 // bytes
#define MAX_CONSTANTS ((1u << (8 * OFFSET_SIZE)) - 1) // 16,777,215
typedef enum {
  OC_FALSE = 0,
  OC_TRUE,
  OC_PRINTI,
  OC_PRINTD,
  OC_PRINTS,
  OC_EXIT,
  OC_CONST,
  OC_PUSH,
  OC_POP,
  OC_SWP,
  OC_DUP,
  OC_AND,
  OC_OR,
  OC_NOT,
  OC_IADD,
  OC_FADD,
  OC_I2F,
  OC_F2I,
  OC_SUB,
  OC_IDIV,
  OC_FDIV,
  OC_MULT,
  OC_LESS,
  OC_HIGHER,
  OC_EQ,
  OC_NEQ,
  OC_NEG,
  OC_LESS_EQ,
  OC_HIGHER_EQ,
  OC_GET_GLOBAL,
  OC_SET_GLOBAL,
  OC_JMP,
  OC_JZ,
  OC_JNZ,
  OC_CALL,
  OC_RETURN
} OpCode;
typedef struct {
  size_t number;
  size_t occurances;
} Line;
GEN_DA_HEAD(olo_u8, OpCodeArray)
GEN_DA_HEAD(Line, LineArray)
GEN_DA_HEAD(Value, ValueArray)
typedef struct {
  LineArray lines;
  size_t last_line;
} Lines;

typedef struct {
  OpCodeArray code;
  Lines lines;
  ValueArray constants;
  Arena str_literals;
} Bytecode;
void init_bytecode(Bytecode *b);
void deinit_bytecode(Bytecode *b);
void add_line(Lines *l, size_t line);
// get the line number of an op_code, returns 0 if not found, first line number
// is one
size_t get_line(Lines *l, size_t offset);
void add_opcode(Bytecode *b, OpCode opcode, size_t line);
olo_i64 add_const(Bytecode *b, Value value);
void emit_const(Bytecode *b, size_t index);
void dump_bytecode(Bytecode *b);
#endif
