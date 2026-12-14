#include "pipeline_test.h"
#include "olo_compile.h"
#include "olo_sema.h"
#include "olo_vm.h"

#include <stdio.h>
#include <stdlib.h>

bool pipeline_test(void) {
    FILE *file = fopen("pipeline_test.tmp", "w");
    if (!file) return false;
    fputs("x: int = 40 + 2", file);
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
                 vm.globals.items[0].as.integer == 42;
    }

    free_vm(&vm);
    deinit_compiler(&compiler);
    remove("pipeline_test.tmp");
    return passed;
}
