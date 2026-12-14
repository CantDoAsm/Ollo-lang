#include "parser_test.h"
#include "olo_compile.h"

#include <stdio.h>
#include <stdlib.h>

static bool write_source(const char *source) {
    FILE *file = fopen("parser_test.tmp", "w");
    if (!file) return false;
    fputs(source, file);
    fclose(file);
    return true;
}

bool parser_test(void) {
    olo_Compiler compiler;
    if (!write_source("1 + 2 * 3") ||
        !init_compiler(&compiler, "parser_test.tmp")) return false;

    bool passed = parse_ast(&compiler.parser) &&
                  compiler.parser.head &&
                  compiler.parser.head->lhs &&
                  compiler.parser.head->lhs->kind == ND_BINARY &&
                  compiler.parser.head->lhs->token.type == TK_ADD;

    deinit_compiler(&compiler);
    remove("parser_test.tmp");
    return passed;
}
