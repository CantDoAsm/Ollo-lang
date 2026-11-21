#include "olo_compile.h"
#include "common.h"
#include "olo_bytecode.h"
#include "olo_lexer.h"
#include "olo_parse.h"
#include "olo_value.h"
#include <stdio.h>
#include <string.h>
    bool init_compiler(olo_Compiler *compiler, const char *source){
    init_bytecode(&compiler->bytecode);
    compiler->n_symbols = 0;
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
    //TODO: add compiling variables
    if (node == NULL) return false;
    if (node->kind == ND_PROGRAM) {
        for (Node *statement = node->lhs; statement != NULL;
             statement = statement->next) {
            if (!compile_node(compiler, statement)) {
                return false;
            }
        }
        return true;
    }
    else if (node->kind == ND_INT) {
        olo_i64 index = add_const(&compiler->bytecode, NUM_AS_VAL(node->token.value.integer));
        if (index < 0) return false;
        emit_const(&compiler->bytecode, (size_t)index);
        return true;
    }
    else if (node->kind == ND_BINARY) {
        if (!compile_node(compiler, node->lhs) || !compile_node(compiler, node->rhs))
         return false;
        OpCode opcode;
          switch (node->token.type) {
        case TK_ADD:  opcode = OC_ADD;  break;
        case TK_SUB:  opcode = OC_SUB;  break;
        case TK_MULT: opcode = OC_MULT; break;
        case TK_DIV:  opcode = OC_FDIV;  break;
        default: return false;
    }
    add_opcode(&compiler->bytecode, opcode, 1);
    return true;
    } else if (node->kind == ND_VAR_DECL){
        char *name = node->token.value.string;
        if (compiler->n_symbols >=
            sizeof(compiler->symbols) / sizeof(compiler->symbols[0])) {
            fprintf(stderr, "compile error: too many global variables\n");
            return false;
        }
        if(!compile_node(compiler, node->lhs)) return false;
        // variables are integer-type only for now. will add type checking and sema later
        compiler->symbols[compiler->n_symbols] = (Symbol){name, compiler->n_symbols};
        compiler->n_symbols++;
        add_opcode(&compiler->bytecode, OC_ISET_GLOBAL,
           compiler->parser.lexer.line);
        append_olo_u8_da(&compiler->bytecode.code,
                 (olo_u8)(compiler->n_symbols - 1));
        return true;

    } else if (node->kind == ND_VARIABLE) {
        const char *name = node->token.value.string;
        for (size_t i = 0; i < compiler->n_symbols; ++i){
            if (strcmp(compiler->symbols[i].name, name) == 0) {
                add_opcode(&compiler->bytecode, OC_IGET_GLOBAL, compiler->parser.lexer.line);
                append_olo_u8_da(&compiler->bytecode.code, (olo_u8)compiler->symbols[i].slot);
                return true;
            }
        }
        return false;
    }
    return false;
}