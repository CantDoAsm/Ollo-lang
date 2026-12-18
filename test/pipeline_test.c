#include "pipeline_test.h"
#include "olo_compile.h"
#include "olo_sema.h"
#include "olo_vm.h"

#include <stdio.h>
#include <stdlib.h>

bool pipeline_test(void) {
    FILE *file = fopen("pipeline_test.tmp", "w");
    if (!file) return false;
    fputs("x: int = 1\n"
          "x = x + 1\n"
          "{\n"
          "    x: int = 2\n"
          "    x = x + 3\n"
          "    print(x)\n"
          "{\n"
          "        x: int = 3\n"
          "        x = x + 4\n"
          "    print(x)\n"
          "    }\n"
          "    x = x + 1\n"
          "    print(x)\n"
          "}\n"
          "x = x + 1\n"
          "print(x)\n",
          file);
    fclose(file);

    olo_Compiler compiler;
    if (!init_compiler(&compiler, "pipeline_test.tmp")) {
        remove("pipeline_test.tmp");
        return false;
    }

    bool passed = parse_ast(&compiler.parser) &&
                  analyze_program(compiler.parser.head, "pipeline_test.tmp") &&
                  compile_node(&compiler, compiler.parser.head);

    olo_VM vm;
    init_vm(&vm);
    if (passed) {
        deinit_bytecode(&vm.chunk);
        vm.chunk = compiler.bytecode;
        compiler.bytecode = (Bytecode){0};
        passed = run_vm(&vm) == ER_NO_ERR &&
                 vm.globals.count == 1 &&
                 vm.globals.items[0].as.integer == 3 &&
                 vm.stack.count == 0;
    }

    free_vm(&vm);
    deinit_compiler(&compiler);
    remove("pipeline_test.tmp");
    return passed;
}
