#include "compiler_test.h"
#include "olo_compile.h"
#include "olo_sema.h"

#include <stdio.h>
#include <stdlib.h>

bool compiler_test(void) {
    FILE *file = fopen("compiler_test.tmp", "w");
    if (!file) return false;
    fputs("struct Point { x: int, y: int }\n"
          "point: Point = { x = 40, y = 2 }\n"
          "fn main() {\n"
          "    print(point.x)\n"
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
                  compile_node(&compiler, compiler.parser.head);

    deinit_compiler(&compiler);
    remove("compiler_test.tmp");
    return passed;
}
