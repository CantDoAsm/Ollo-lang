#include "parser_test.h"
#include "olo_parse.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool write_source(const char *source) {
    FILE *file = fopen("parser_test.tmp", "w");
    if (!file) {
        return false;
    }
    bool written = fputs(source, file) >= 0;
    bool closed = fclose(file) == 0;
    return written && closed;
}

static bool parse_source(const char *source, bool expected_success) {
    if (!write_source(source)) {
        return false;
    }

    olo_Parser parser;
    if (!init_parser(&parser, "parser_test.tmp")) {
        remove("parser_test.tmp");
        return false;
    }

    bool parsed = parse_ast(&parser);
    bool passed = parsed == expected_success &&
                  (parsed ? !parser.had_error : parser.had_error);
    deinit_parser(&parser);
    remove("parser_test.tmp");
    return passed;
}

static bool function_ast_test(void) {
    const char *source =
        "fn compute(x: int, y: float) -> boolean {}\n"
        "next: int = 1";
    if (!write_source(source)) {
        return false;
    }

    olo_Parser parser;
    if (!init_parser(&parser, "parser_test.tmp")) {
        remove("parser_test.tmp");
        return false;
    }

    bool passed = parse_ast(&parser);
    Node *function = passed && parser.head ? parser.head->lhs : NULL;
    Node *x = function ? function->params : NULL;
    Node *y = x ? x->next : NULL;
    Node *following_statement = function ? function->next : NULL;
    passed = passed && !parser.had_error &&
             function && function->kind == ND_FN_DECL &&
             function->lhs && function->lhs->kind == ND_VARIABLE &&
             strcmp(function->lhs->token.value.string, "compute") == 0 &&
             x && x->kind == ND_PARAM &&
             strcmp(x->token.value.string, "x") == 0 &&
             x->declared_type == TK_INT &&
             y && y->kind == ND_PARAM &&
             strcmp(y->token.value.string, "y") == 0 &&
             y->declared_type == TK_FLOAT && !y->next &&
             function->declared_type == TK_BOOL &&
             function->rhs && function->rhs->kind == ND_BLOCK &&
             following_statement && following_statement->kind == ND_VAR_DECL;

    deinit_parser(&parser);
    remove("parser_test.tmp");
    return passed;
}

static bool function_call_ast_test(void) {
    const char *source =
        "foo()\n"
        "x: int = bar(1, inner())\n"
        "print(foo(1) + 2)";
    if (!write_source(source)) {
        return false;
    }

    olo_Parser parser;
    if (!init_parser(&parser, "parser_test.tmp")) {
        remove("parser_test.tmp");
        return false;
    }

    bool passed = parse_ast(&parser);
    Node *statement_call = passed && parser.head ? parser.head->lhs : NULL;
    Node *declaration = statement_call ? statement_call->next : NULL;
    Node *initializer_call = declaration ? declaration->lhs : NULL;
    Node *first_argument = initializer_call ? initializer_call->lhs : NULL;
    Node *nested_call = first_argument ? first_argument->next : NULL;
    Node *print = declaration ? declaration->next : NULL;
    Node *binary = print ? print->lhs : NULL;
    Node *expression_call = binary ? binary->lhs : NULL;

    passed = passed && !parser.had_error &&
             statement_call && statement_call->kind == ND_FN_CALL &&
             strcmp(statement_call->token.value.string, "foo") == 0 &&
             !statement_call->lhs &&
             declaration && declaration->kind == ND_VAR_DECL &&
             initializer_call && initializer_call->kind == ND_FN_CALL &&
             strcmp(initializer_call->token.value.string, "bar") == 0 &&
             first_argument && first_argument->kind == ND_INT &&
             nested_call && nested_call->kind == ND_FN_CALL &&
             strcmp(nested_call->token.value.string, "inner") == 0 &&
             !nested_call->lhs && !nested_call->next &&
             print && print->kind == ND_PRINT &&
             binary && binary->kind == ND_BINARY &&
             expression_call && expression_call->kind == ND_FN_CALL &&
             strcmp(expression_call->token.value.string, "foo") == 0 &&
             expression_call->lhs &&
             expression_call->lhs->kind == ND_INT;

    deinit_parser(&parser);
    remove("parser_test.tmp");
    return passed;
}

bool parser_test(void) {
    static const char *invalid_function_declarations[] = {
        "fn () {}",
        "fn f {}",
        "fn f(1: int) {}",
        "fn f(x int) {}",
        "fn f(x: ) {}",
        "fn f(x: string) {}",
        "fn f(x: int y: int) {}",
        "fn f(x: int,) {}",
        "fn f(x: int {}",
        "fn f() -> {}",
        "fn f() -> string {}",
        "fn f() -> int",
        "fn f() {",
    };
    static const char *invalid_function_calls[] = {
        "foo(,)",
        "foo(1,)",
        "foo(1 2)",
        "foo(1",
    };

    if (!parse_source("1 + 2 * 3", true) ||
        !parse_source("fn empty() {}", true) ||
        !parse_source(        "fn typed(x: int, y: float) -> boolean {}", true) ||
        !parse_source("fn returning() -> int {\n return 1\n}", true) ||
        !parse_source("return", true) ||
        !function_ast_test() || !parse_source("foo()", true) ||
        !function_call_ast_test()) {
        return false;
    }

    for (size_t i = 0;
         i < sizeof(invalid_function_declarations) /
                 sizeof(invalid_function_declarations[0]);
         ++i) {
        if (!parse_source(invalid_function_declarations[i], false)) {
            return false;
        }
    }
    for (size_t i = 0;
         i < sizeof(invalid_function_calls) /
                 sizeof(invalid_function_calls[0]);
         ++i) {
        if (!parse_source(invalid_function_calls[i], false)) {
            return false;
        }
    }
    return true;
}
