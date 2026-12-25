#include "compiler_test.h"
#include "olo_compile.h"
#include "olo_sema.h"

#include <stdio.h>
#include <stdlib.h>

bool compiler_test(void) {
    FILE *file = fopen("compiler_test.tmp", "w");
    if (!file) return false;
    fputs("fn main() {\n"
          "    x: int = 40 + 2\n"
          "}",
          file);
    fclose(file);

    olo_Compiler compiler;
    if (!init_compiler(&compiler, "compiler_test.tmp")) {
        remove("compiler_test.tmp");
        return false;
    }

    bool passed = parse_ast(&compiler.parser) &&
                  analyze_program(compiler.parser.head, "compiler_test.tmp") &&
                  compile_node(&compiler, compiler.parser.head) &&
                  compiler.bytecode.constants.count == 3;

    deinit_compiler(&compiler);
    remove("compiler_test.tmp");
    return passed;
}
