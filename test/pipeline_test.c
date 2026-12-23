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
    fputs("forward_result: int = add(40, 2)\n"
          "fn twice(value: int) -> int {\n"
          "    return add(value, value)\n"
          "}\n"
          "fn add(a: int, b: int) -> int {\n"
          "    return a + b\n"
          "}\n"
          "fn factorial(n: int) -> int {\n"
          "    if n == 0 {\n"
          "        return 1\n"
          "    } else {\n"
          "        return n * factorial(n - 1)\n"
          "    }\n"
          "}\n"
          "fn plus_one(n: int) -> int {\n"
          "    value: int = n + 1\n"
          "    return value\n"
          "}\n"
          "fn noop() {}\n"
          "noop()\n"
          "result: int = add(plus_one(20), twice(21))\n"
          "factorial_result: int = factorial(5)\n",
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
                 vm.globals.count == 4 &&
                 vm.globals.items[0].as.integer == 3 &&
                 vm.globals.items[1].as.integer == 42 &&
                 vm.globals.items[2].as.integer == 63 &&
                 vm.globals.items[3].as.integer == 120 &&
                 vm.stack.count == 0;
    }

    free_vm(&vm);
    deinit_compiler(&compiler);
    remove("pipeline_test.tmp");
    return passed;
}
