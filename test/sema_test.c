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
           test_source("x: int = 1\n{\n x: int = 2\n x = x + 1\n}", true);
}
