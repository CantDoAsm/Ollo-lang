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

static bool struct_ast_test(void) {
    const char *source =
        "struct Point {\n"
        "  x: int,\n"
        "  y: float\n"
        "}\n"
        "fn main() {}";
    if (!write_source(source)) {
        return false;
    }

    olo_Parser parser;
    if (!init_parser(&parser, "parser_test.tmp")) {
        remove("parser_test.tmp");
        return false;
    }

    bool passed = parse_ast(&parser);
    Node *structure = passed && parser.head ? parser.head->lhs : NULL;
    Node *x = structure ? structure->params : NULL;
    Node *y = x ? x->next : NULL;
    passed = passed && !parser.had_error &&
             structure && structure->kind == ND_STRUCT_DEF &&
             structure->rhs && structure->rhs->kind == ND_VARIABLE &&
             strcmp(structure->rhs->token.value.string, "Point") == 0 &&
             x && x->kind == ND_PARAM &&
             strcmp(x->token.value.string, "x") == 0 &&
             x->declared_type == TK_INT &&
             y && y->kind == ND_PARAM &&
             strcmp(y->token.value.string, "y") == 0 &&
             y->declared_type == TK_FLOAT && !y->next;

    deinit_parser(&parser);
    remove("parser_test.tmp");
    return passed;
}

static bool struct_literal_ast_test(void) {
    const char *source =
        "point: Vector2 = { x = 5, y = 10 }\n"
        "empty: Vector2 = {}";
    if (!write_source(source)) {
        return false;
    }

    olo_Parser parser;
    if (!init_parser(&parser, "parser_test.tmp")) {
        remove("parser_test.tmp");
        return false;
    }

    bool passed = parse_ast(&parser);
    Node *point = passed && parser.head ? parser.head->lhs : NULL;
    Node *literal = point ? point->lhs : NULL;
    Node *x = literal ? literal->params : NULL;
    Node *y = x ? x->next : NULL;
    Node *empty = point ? point->next : NULL;
    Node *empty_literal = empty ? empty->lhs : NULL;
    passed = passed && !parser.had_error &&
             point && point->kind == ND_VAR_DECL &&
             point->declared_type == TK_IDENTIFIER &&
             strcmp(point->type_token.value.string, "Vector2") == 0 &&
             literal && literal->kind == ND_STRUCT_LIT &&
             x && x->kind == ND_FIELD_INIT &&
             strcmp(x->token.value.string, "x") == 0 &&
             x->lhs && x->lhs->kind == ND_INT &&
             x->lhs->token.value.integer == 5 &&
             y && y->kind == ND_FIELD_INIT &&
             strcmp(y->token.value.string, "y") == 0 &&
             y->lhs && y->lhs->kind == ND_INT &&
             y->lhs->token.value.integer == 10 && !y->next &&
             empty && empty->kind == ND_VAR_DECL &&
             empty_literal && empty_literal->kind == ND_STRUCT_LIT &&
             !empty_literal->params;

    deinit_parser(&parser);
    remove("parser_test.tmp");
    return passed;
}

static bool struct_member_access_ast_test(void) {
    const char *source =
        "point: Vector2 = { x = 5, y = 10 }\n"
        "print(point.x, point.position.x, point.x + 1)";
    if (!write_source(source)) {
        return false;
    }

    olo_Parser parser;
    if (!init_parser(&parser, "parser_test.tmp")) {
        remove("parser_test.tmp");
        return false;
    }

    bool passed = parse_ast(&parser);
    Node *declaration = passed && parser.head ? parser.head->lhs : NULL;
    Node *print = declaration ? declaration->next : NULL;
    Node *x_access = print && print->kind == ND_PRINT ? print->lhs : NULL;
    Node *chained_access = x_access ? x_access->next : NULL;
    Node *binary = chained_access ? chained_access->next : NULL;
    Node *nested_access = chained_access ? chained_access->lhs : NULL;
    passed = passed && !parser.had_error &&
             declaration && declaration->kind == ND_VAR_DECL &&
             print && print->kind == ND_PRINT &&
             x_access && x_access->kind == ND_MEMBER &&
             strcmp(x_access->token.value.string, "x") == 0 &&
             x_access->lhs && x_access->lhs->kind == ND_VARIABLE &&
             strcmp(x_access->lhs->token.value.string, "point") == 0 &&
             chained_access && chained_access->kind == ND_MEMBER &&
             strcmp(chained_access->token.value.string, "x") == 0 &&
             nested_access && nested_access->kind == ND_MEMBER &&
             strcmp(nested_access->token.value.string, "position") == 0 &&
             nested_access->lhs &&
             nested_access->lhs->kind == ND_VARIABLE &&
             binary && binary->kind == ND_BINARY &&
             binary->token.type == TK_ADD &&
             binary->lhs && binary->lhs->kind == ND_MEMBER &&
             strcmp(binary->lhs->token.value.string, "x") == 0 &&
             binary->rhs && binary->rhs->kind == ND_INT;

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
        "fn f(x: int y: int) {}",
        "fn f(x: int,) {}",
        "fn f(x: int {}",
        "fn f() -> {}",
        "fn f() -> int",
        "fn f() {",
    };
    static const char *invalid_function_calls[] = {
        "foo(,)",
        "foo(1,)",
        "foo(1 2)",
        "foo(1",
    };
    static const char *invalid_structs[] = {
        "struct Point { x int }",
        "struct Point { x: int, }",
        "struct Point { x: int",
        "struct Point {} fn main() {}",
    };
    static const char *invalid_struct_literals[] = {
        "point: Vector2 = { = 5 }",
        "point: Vector2 = { x 5 }",
        "point: Vector2 = { x = }",
        "point: Vector2 = { x = 5, }",
        "point: Vector2 = { x = 5",
    };
    static const char *invalid_member_access[] = {
        "print(point.)",
        "print(point..x)",
        "print(.x)",
    };

    if (!parse_source("1 + 2 * 3", true) ||
        !parse_source("fn empty() {}", true) ||
        !parse_source(        "fn typed(x: int, y: float) -> boolean {}", true) ||
        !parse_source("fn typed_user_type(point: Vector2) {}", true) ||
        !parse_source("fn returns_user_type() -> Vector2 {}", true) ||
        !parse_source("fn returning() -> int {\n return 1\n}", true) ||
        !parse_source("struct Empty {}", true) ||
        !parse_source("struct UserField { value: Vector2 }", true) ||
        !parse_source("return", true) ||
        !function_ast_test() || !struct_ast_test() ||
        !struct_literal_ast_test() ||
        !struct_member_access_ast_test() ||
        !parse_source("foo()", true) ||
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
    for (size_t i = 0;
         i < sizeof(invalid_structs) / sizeof(invalid_structs[0]);
         ++i) {
        if (!parse_source(invalid_structs[i], false)) {
            return false;
        }
    }
    for (size_t i = 0;
         i < sizeof(invalid_struct_literals) /
                 sizeof(invalid_struct_literals[0]);
         ++i) {
        if (!parse_source(invalid_struct_literals[i], false)) {
            return false;
        }
    }
    for (size_t i = 0;
         i < sizeof(invalid_member_access) /
                 sizeof(invalid_member_access[0]);
         ++i) {
        if (!parse_source(invalid_member_access[i], false)) {
            return false;
        }
    }
    return true;
}
