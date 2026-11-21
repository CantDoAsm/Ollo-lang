#ifndef OLO_COMPILE_H
#define OLO_COMPILE_H
#include "olo_bytecode.h"
#include "olo_parse.h"
typedef struct {
    const char *name;
    size_t slot;
} Symbol;
typedef struct {
    olo_Parser parser;
    Bytecode bytecode;
    Symbol symbols[16];
    size_t n_symbols;
} olo_Compiler;
bool init_compiler(olo_Compiler *compiler, const char *source);
bool compile_node(olo_Compiler *compiler, Node *node);
void deinit_compiler(olo_Compiler *compiler);
#endif 