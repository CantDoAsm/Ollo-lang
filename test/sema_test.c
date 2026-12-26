#include "sema_test.h"
#include "olo_compile.h"
#include "olo_sema.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool test_source_raw(const char *source, bool should_pass) {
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
    if (!passed) {
        fprintf(stderr, "semantic test mismatch for source:\n%s\n", source);
    }
    return passed;
}

static bool test_source(const char *source, bool should_pass) {
    char wrapped[8192];
    if (strstr(source, "fn ") == NULL) {
        snprintf(wrapped, sizeof(wrapped), "fn main() {\n%s\n}\n", source);
    } else if (strstr(source, "fn main(") == NULL) {
        snprintf(wrapped, sizeof(wrapped), "%s\nfn main() {}\n", source);
    } else {
        snprintf(wrapped, sizeof(wrapped), "%s", source);
    }
    return test_source_raw(wrapped, should_pass);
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
                       "fn main() {\n result: int = add(1, 2)\n}",
                       true) &&
           test_source("fn inspect(value: int) {\n print(value)\n}\n"
                       "fn main() {\n inspect(1)\n}",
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
           test_source("fn add(a: int, b: int) -> int {}\n"
                       "fn main() {\n add(1)\n}",
                       false) &&
           test_source("fn add(a: int) -> int {}\n"
                       "fn main() {\n add(1.5)\n}",
                       false) &&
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
           test_source("fn value() {}\nvalue: int = 1", false) &&
           test_source_raw("struct Point { x: int, y: float }\n"
                           "fn main() {}",
                           true) &&
           test_source_raw("struct Point { x: int, x: float }\n"
                           "fn main() {}",
                           false) &&
           test_source_raw("struct Point { x: int, y: float }\n"
                           "point: Point = { x = 1, y = 2.5 }\n"
                           "fn main() {}",
                           true) &&
           test_source_raw("struct Point { x: int, y: float }\n"
                           "point: Point = { x = 1 }\n"
                           "fn main() {}",
                           false) &&
           test_source_raw("struct Point { x: int }\n"
                           "point: Point = { y = 1 }\n"
                           "fn main() {}",
                           false) &&
           test_source_raw("struct Point { x: int }\n"
                           "point: Point = { x = 1.5 }\n"
                           "fn main() {}",
                           false) &&
           test_source_raw("struct Point { x: int }\n"
                           "point: Point = { x = 1 }\n"
                           "fn main() {\n print(point.x)\n }",
                           true) &&
           test_source_raw("struct Point { x: int }\n"
                           "point: Point = { x = 1 }\n"
                           "fn main() {\n print(point.y)\n }",
                           false) &&
           test_source_raw("struct Point { x: int }\n"
                           "point: Point = { x = 1 }\n"
                           "fn main() {\n point.x = 2\n }",
                           true) &&
           test_source_raw("struct Point { x: int }\n"
                           "point: Point = { x = 1 }\n"
                           "fn main() {\n point.x = 2.5\n }",
                           false) &&
           test_source_raw("struct Position { x: int }\n"
                           "struct Entity { position: Position }\n"
                           "entity: Entity = { position = { x = 3 } }\n"
                           "fn main() {\n"
                           " entity.position.x = 4\n"
                           " print(entity.position.x)\n"
                           "}",
                           true) &&
           test_source_raw("struct Point {}\n"
                           "struct Point {}\n"
                           "fn main() {}",
                           false) &&
           test_source_raw("struct Point {}\n"
                           "Point: int = 1\n"
                           "fn main() {}",
                           false) &&
           test_source_raw("struct Point {}\n"
                           "fn Point() {}\n"
                           "fn main() {}",
                           false) &&
           test_source_raw("fn Point() {}\n"
                           "struct Point {}\n"
                           "fn main() {}",
                           false) &&
           test_source_raw("struct Point {}\n"
                           "fn main() {\n"
                           " print(Point)\n"
                           "}",
                           false) &&
           test_source_raw("fn main() {\n"
                           " struct Point {}\n"
                           "}",
                           false) &&
           test_source_raw("fn helper() {}", false) &&
           test_source_raw("fn main(value: int) {}", false) &&
           test_source_raw("fn main() -> int {\n return 1\n}", false) &&
           test_source_raw("x: int = 1\nprint(x)\nfn main() {}", false) &&
           test_source_raw("fn main() {\n print(global_value)\n}\n"
                           "global_value: int = 42",
                           true) &&
           test_source_raw("global_value: int = 42\n"
                           "print(global_value)\n"
                           "fn main() {}",
                           false) &&
           test_source_raw("global_value: int = 42\n"
                           "global_value: int = 2\n"
                           "fn main() {}",
                           false);
}
