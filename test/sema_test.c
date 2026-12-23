#include "sema_test.h"
#include "olo_compile.h"
#include "olo_sema.h"

#include <stdio.h>
#include <stdlib.h>

static bool test_source(const char *source, bool should_pass) {
    FILE *file = fopen("sema_test.tmp", "w");
    if (!file) return false;
    fputs(source, file);
    fclose(file);

    olo_Compiler compiler;
    if (!init_compiler(&compiler, "sema_test.tmp")) {
        remove("sema_test.tmp");
        return false;
    }

    bool passed = parse_ast(&compiler.parser) &&
                  (analyze_program(compiler.parser.head, "sema_test.tmp") == should_pass);

    deinit_compiler(&compiler);
    remove("sema_test.tmp");
    return passed;
}

bool sema_test(void) {
    return test_source("x: int = 1 + 2", true) &&
           test_source("x: int = 1.5", false) &&
           test_source("x: int = 1\n"
                       "{\n x: int = 2\n print(x)\n}\n"
                       "print(x)",
                       true) &&
           test_source("x: int = 1\n"
                       "{\n x: int = 2\n"
                       " {\n  x: int = 3\n  print(x)\n }\n"
                       " print(x)\n}\n"
                       "print(x)",
                       true) &&
           test_source("{\n x: int = 2\n}\nprint(x)", false) &&
           test_source("{\n x: int = 1\n x: int = 2\n}", false) &&
           test_source("x: int = 1\nx = x + 1", true) &&
           test_source("x = 1", false) &&
           test_source("x: int = 1\nx = 1.5", false) &&
           test_source("x: int = 1\n{\n x: int = 2\n x = x + 1\n}", true) &&
           test_source("fn add(a: int, b: int) -> int {\n"
                       " return a + b\n"
                       "}\n"
                       "result: int = add(1, 2)",
                       true) &&
           test_source("fn inspect(value: int) {\n print(value)\n}\n"
                       "inspect(1)",
                       true) &&
           test_source("fn first() -> int {\n return second()\n}\n"
                       "fn second() -> int {\n return 1\n}",
                       true) &&
           test_source("fn stop() {\n return\n}",
                       true) &&
           test_source("fn choose(flag: boolean) -> int {\n"
                       " if flag {\n  return 1\n } else {\n  return 2\n }\n"
                       "}",
                       true) &&
           test_source("fn add(a: int, b: int) -> int {}\nadd(1)", false) &&
           test_source("fn add(a: int) -> int {}\nadd(1.5)", false) &&
           test_source("return 1", false) &&
           test_source("fn bad() -> int {\n return\n}", false) &&
           test_source("fn bad() -> int {\n return false\n}", false) &&
           test_source("fn bad() {\n return 1\n}", false) &&
           test_source("fn bad() -> int {}", false) &&
           test_source("fn bad(flag: boolean) -> int {\n"
                       " if flag {\n  return 1\n }\n"
                       "}",
                       false) &&
           test_source("missing()", false) &&
           test_source("fn duplicate(value: int, value: int) {}", false) &&
           test_source("fn duplicate() {}\nfn duplicate() {}", false) &&
           test_source("fn value() {}\nvalue: int = 1", false);
}
