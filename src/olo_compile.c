#include "olo_compile.h"
#include "common.h"
#include "olo_bytecode.h"
#include "olo_lexer.h"
#include "olo_parse.h"
#include "olo_value.h"

    bool init_compiler(olo_Compiler *compiler, const char *source){
    init_bytecode(&compiler->bytecode);
    if(!init_parser(&compiler->parser, source)) {
        return false;
    }
    return true;
}
void deinit_compiler(olo_Compiler *compiler){
    deinit_bytecode(&compiler->bytecode);
    deinit_parser(&compiler->parser);
}

bool compile_node(olo_Compiler *compiler, Node *node){
    if (node == NULL) return false;
    if (node->kind == ND_INT) {
        olo_i64 index = add_const(&compiler->bytecode, NUM_AS_VAL(node->token.value.integer));
        if (index < 0) return false;
        emit_const(&compiler->bytecode, (size_t)index);
        return true;
    }
    else if (node->kind == ND_BINARY) {
        if(!compile_node(compiler, node->lhs)) return false;
        if(!compile_node(compiler, node->rhs)) return false;

        OpCode opcode;
          switch (node->token.type) {
        case TK_ADD:  opcode = OC_ADD;  break;
        case TK_SUB:  opcode = OC_SUB;  break;
        case TK_MULT: opcode = OC_MULT; break;
        case TK_DIV:  opcode = OC_DIV;  break;
        default: return false;
    }
    add_opcode(&compiler->bytecode, opcode, 1);
    return true;
    }
    return false;
}