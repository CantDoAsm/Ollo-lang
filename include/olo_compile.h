#ifndef OLO_COMPILE_H
#define OLO_COMPILE_H
#include "olo_bytecode.h"
#include "olo_ht.h"
#include "olo_parse.h"
#include "olo_value.h"
typedef struct {
  size_t slot;
  ValueType type;
  bool local;
} Symbol;
GEN_HT_HEAD(Symbol, SymbolEntry, SymbolTable)
typedef struct CompilerScope CompilerScope;
struct CompilerScope {
  SymbolTable symbols;
  CompilerScope *parent;
  size_t local_count;
};
typedef struct {
  olo_Parser parser;
  Bytecode bytecode;
  SymbolTable symbol_table;
  size_t next_slot;
  size_t local_count;
  CompilerScope *scope;
} olo_Compiler;

bool init_compiler(olo_Compiler *compiler, const char *source);
bool compile_node(olo_Compiler *compiler, Node *node);
void deinit_compiler(olo_Compiler *compiler);
#endif
