#include "olo_compile.h"
#include "olo_error.h"
#include "olo_sema.h"
#include "olo_vm.h"
#include <assert.h>
#include <stdio.h>
#define ARENA_IMPLEMENTATION
#include "arena.h"
#define OLLO_VERSION "v0.1"
static void print_help(FILE *f) {
  if (!f)
    return;
  fprintf(f, "usage: ollo [option/source]\n");
  fprintf(f, "-h: Display help message\n");
    fprintf(f, "-v: Print the version\n");
}
int main(int argc, char **argv) {

  assert(sizeof(double) == 8 && "host does not support 64-bit floats.");
  if (argc < 2) {
    olo_report_error(NULL, 0, "usage: ollo [option/source]\n");
    return 1;
  }
    char *file_path = argv[1];
    if (argv[1][0] == '-') {
      switch (argv[1][1]) {
      case 'h':
        print_help(stdout);
        return 0;
      case 'v':
        puts("ollo " OLLO_VERSION "\n");
        return 0;
      default:
        fprintf(stderr, "unknown flag '%s'\n", argv[1]);
        return 1;
      }
    }
  if (!file_path) {
    olo_report_error(NULL, 0, "no input file provided!\n");
    return 1;
  }
  olo_Compiler compiler;
  if (!init_compiler(&compiler, file_path)) {
    olo_report_error(argv[1], 0, "could not open or initialize source file\n");
    return 1;
  }

  if (!parse_ast(&compiler.parser)) {
    deinit_compiler(&compiler);
    return 1;
  }
  if (!analyze_program(compiler.parser.head, argv[1])) {
    deinit_compiler(&compiler);
    return 1;
  }
  if (!compile_node(&compiler, compiler.parser.head)) {
    deinit_compiler(&compiler);
    return 1;
  }
  olo_VM vm;
  init_vm(&vm);
  vm.source_path = argv[1];

  deinit_bytecode(&vm.chunk);
  vm.chunk = compiler.bytecode;
  compiler.bytecode = (Bytecode){0};

  ExecResult result = run_vm(&vm);

  free_vm(&vm);
  deinit_compiler(&compiler);
  return result == ER_NO_ERR ? 0 : 1;
}
