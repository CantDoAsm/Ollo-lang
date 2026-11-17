//#include "olo_bytecode.h"
//#include "olo_value.h"
//#include "olo_vm.h"
#include "olo_lexer.h"
#include <stdio.h>
#include <assert.h>
int main(int argc, char **argv) {
  //Value hello_world =   CSTR_AS_VAL("hello world!");
 // pedantic assurance that the types are exact-width
  assert(sizeof(double) == 8 && "Architecture does not support 64-bit floats.");
  assert(argc == 2 && "usage: ollo <source>");
  olo_Lexer lexer;

  init_lexer_state(&lexer, argv[1]);
  Token t = {0};
  while ((t = next_token(&lexer)).type != TK_EOF){
    printf("token: %d\n", t.type);
  }
  deinit_lexer_state(&lexer);
  /*
  olo_VM vm;
  init_vm(&vm);
  olo_i64 index = add_const(&vm.chunk, NUM_AS_VAL(12));
  emit_const(&vm.chunk, index);
  index = add_const(&vm.chunk, NUM_AS_VAL(41));
  emit_const(&vm.chunk, index);
  add_opcode(&vm.chunk, OC_ADD, 1);
  add_opcode(&vm.chunk, OC_PRINTI, 3);
  add_opcode(&vm.chunk, OC_EXIT, 4);
  ExecResult result = run_vm(&vm);
  printf("exec result: %s\n", result == 0? "ok" : "bad");
  */
  puts("hello"); // the immortal first hello world line
  return 0;
}
