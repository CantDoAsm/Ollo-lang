#include "olo_compile.h"
#include "olo_sema.h"
#include "olo_vm.h"
#include <stdio.h>
#include <assert.h>
int main(int argc, char **argv) {
  
  assert(sizeof(double) == 8 && "Architecture does not support 64-bit floats.");
  if (argc != 2) {
    fprintf(stderr, "usage: ollo <source>\n");
    return 1;
  }

  olo_Compiler compiler;
  if (!init_compiler(&compiler, argv[1])) {
    fprintf(stderr, "could not open source file: %s\n", argv[1]);
    return 1;
  }

  if (!parse_ast(&compiler.parser)) {
    deinit_compiler(&compiler);
    return 1;
  }
  if (!analyze_program(compiler.parser.head)) {
    deinit_compiler(&compiler);
    return 1;
  }
  if (!compile_node(&compiler, compiler.parser.head)) {
    fprintf(stderr, "could not compile program\n");
    deinit_compiler(&compiler);
    return 1;
  }

  olo_VM vm;
  init_vm(&vm);

  deinit_bytecode(&vm.chunk);
  vm.chunk = compiler.bytecode;
  compiler.bytecode = (Bytecode){0};

  ExecResult result = run_vm(&vm);
  if (result == ER_NO_ERR) {
    dump_stack(&vm);
  }

  free_vm(&vm);
  deinit_compiler(&compiler);
  return result == ER_NO_ERR ? 0 : 1;
}
