#ifndef BYTECODE_H
#define BYTECODE_H
#include "common.h"
#include "da.h"
#include "value.h"
typedef enum {
  OC_PRINT, //
  OC_EXIT,
  OP_CONST,
  OC_RETURN
} OpCodeType;
typedef struct {
  size_t number;
  size_t occurances;
} Line;
GEN_DA_HEAD(u8, OpCode)
GEN_DA_HEAD(Line, Line)
GEN_DA_HEAD(Value, Value)
typedef struct {
  LineArray lines;
  size_t last_line;
} Lines;

typedef struct {
  OpCodeArray code;
  Lines lines;
  ValueArray constants;
} Bytecode;
void init_bytecode(Bytecode *b);
void add_line(Lines *l, size_t line);
// get the line number of an op_code, returns 0 if not found, first line number
// is one
size_t get_line(Lines *l, size_t offset);
#endif
