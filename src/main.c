#include "olo_compile.h"
#include "olo_error.h"
#include "olo_sema.h"
#include "olo_vm.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define ARENA_IMPLEMENTATION
#include "arena.h"
#define OLLO_VERSION "v0.1"
static void print_help(FILE *f) {
  if (!f)
    return;
  fprintf(f, "usage: ollo [--dump-bytecode] <source>\n");
  fprintf(f, "-h: Display help message\n");
  fprintf(f, "-v: Print the version\n");
  fprintf(f, "--dump-bytecode: Dump compiled instructions and exit\n");
}
int main(int argc, char **argv) {

  assert(sizeof(double) == 8 && "host does not support 64-bit floats.");
  if (argc < 2) {
    olo_report_error(NULL, 0, "usage: ollo [--dump-bytecode] <source>\n");
    return 1;
  }
  const char *file_path = NULL;
  bool dump_bytecode_flag = false;
  for (int i = 1; i < argc; ++i) {
    if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
      print_help(stdout);
      return 0;
    }
    if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--version") == 0) {
      puts("ollo " OLLO_VERSION "\n");
      return 0;
    }
    if (strcmp(argv[i], "--dump-bytecode") == 0) {
      dump_bytecode_flag = true;
      continue;
    }
    if (argv[i][0] == '-') {
      fprintf(stderr, "unknown flag '%s'\n", argv[i]);
      return 1;
    }
    if (file_path) {
      fprintf(stderr, "only one source file may be provided\n");
      return 1;
    }
    file_path = argv[i];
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
  if (dump_bytecode_flag) {
    dump_bytecode(&compiler.bytecode);
    deinit_compiler(&compiler);
    return 0;
  }

  olo_VM vm;
  init_vm(&vm);
  vm.source_path = file_path;

  deinit_bytecode(&vm.chunk);
  vm.chunk = compiler.bytecode;
  compiler.bytecode = (Bytecode){0};

  ExecResult result = run_vm(&vm);

  free_vm(&vm);
  deinit_compiler(&compiler);
  return result == ER_NO_ERR ? 0 : 1;
}
