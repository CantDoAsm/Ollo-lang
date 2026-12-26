#ifndef OLO_VM_H
#define OLO_VM_H
#include "olo_bytecode.h"
#include "olo_da.h"
#include "arena.h"

typedef struct {
  const olo_u8 *return_ip;
  size_t base; // stack index of this call's first argument and local slot 0
} CallFrame;

typedef struct {
  Bytecode chunk;
  const olo_u8 *ip;
  const char *source_path;
  ValueArray stack;
  ValueArray globals;
  CallFrame *frames;
  size_t frame_count;
  size_t frame_capacity;
  Arena frame_arena;
  Arena struct_arena;
} olo_VM;

// ER stands for 'Execution Error'.
typedef enum {
  ER_NO_ERR, //
  ER_RUNTIME_ERR
} ExecResult;

void value_push(olo_VM *vm, Value item);
Value value_pop(olo_VM *vm);
void init_vm(olo_VM *vm);
ExecResult run_vm(olo_VM *vm);
void free_vm(olo_VM *vm);
void dump_stack(const olo_VM *vm);
#endif
