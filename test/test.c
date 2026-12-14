#include "parser_test.h"
#include "sema_test.h"
#include "compiler_test.h"
#include "vm_test.h"
#include "pipeline_test.h"
#include "data_test.h"

#include <stdio.h>

#define ARENA_IMPLEMENTATION
#include "arena.h"

static bool run_test(const char *name, bool (*test)(void)) {
    printf("Running %s test... ", name);
    fflush(stdout);

    if (!test()) {
        puts("FAIL");
        return false;
    }

    puts("PASS");
    return true;
}

int main(void) {
    puts("Ollo test suite");

    puts("\nData structure tests:");
    DataResult data = test_data();
    printf("Running dynamic array test... %s\n", data.da_result ? "PASS" : "FAIL");
    printf("Running hash table test... %s\n", data.ht_result ? "PASS" : "FAIL");
    if (!data.da_result || !data.ht_result) return 1;

    puts("\nInterpreter tests:");
    if (!run_test("parser", parser_test)) return 1;
    if (!run_test("semantic analysis", sema_test)) return 1;
    if (!run_test("compiler", compiler_test)) return 1;
    if (!run_test("VM", vm_test)) return 1;
    if (!run_test("full pipeline", pipeline_test)) return 1;

    puts("\nAll data structure and interpreter tests passed.");
    return 0;
}
