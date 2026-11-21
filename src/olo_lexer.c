#include "olo_lexer.h"
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

GEN_DA_IMPL(Token, Tokens)

static void advance_char(olo_Lexer *ls) {
    ls->current_char = fgetc(ls->fp);
}

bool init_lexer_state(olo_Lexer *ls, const char *path) {
    ls->line = 1;
    ls->fp = fopen(path, "r");
    if (!ls->fp) {
        return false;
    }

    init_Token_da(&ls->tokens);
    if (!ls->tokens.items) {
        fclose(ls->fp);
        ls->fp = NULL;
        return false;
    }

    advance_char(ls);
    return true;
}

void deinit_lexer_state(olo_Lexer *ls) {
    if (ls->fp) {
        fclose(ls->fp);
    }
    for (size_t i = 0; i < ls->tokens.count; ++i) {
        Token *token = &ls->tokens.items[i];
        if (token->type == TK_STR_LIT || token->type == TK_IDENTIFIER ||
            token->type == TK_INVALID) {
            free(token->value.string);
        }
    }
    deinit_Token_da(&ls->tokens);
}

static Token make_token(TokenType type) {
    return (Token){.type = type, .value.integer = 0};
}

static bool append_char(char **buffer, size_t *length, size_t *capacity,
                        char value) {
    if (*length + 1 >= *capacity) {
        size_t new_capacity = *capacity ? *capacity * 2 : 16;
        char *new_buffer = realloc(*buffer, new_capacity);
        if (!new_buffer) {
            return false;
        }
        *buffer = new_buffer;
        *capacity = new_capacity;
    }
    (*buffer)[(*length)++] = value;
    (*buffer)[*length] = '\0';
    return true;
}

static const struct {
    const char *str;
    TokenType type;
} Keywords[] = {
    {"if", TK_IF},
    {"else", TK_ELSE},
    {"while", TK_WHILE},
    {"fn", TK_FN},
    {"int", TK_INT},
    {"float", TK_FLOAT},
    {"String", TK_STR},
    {"boolean", TK_BOOL},
    {"return", TK_RETURN},
    {"and", TK_AND},
    {"or", TK_OR},
};

static Token token_from_word(char *word) {
    Token token;
    if (strcmp(word, "true") == 0) {
        token = make_token(TK_TRUE);
    } else if (strcmp(word, "false") == 0) {
        token = make_token(TK_FALSE);
    } else if (strcmp(word, "nil") == 0) {
        token = make_token(TK_NIL);
    } else if (strcmp(word, "print") == 0) {
        token = make_token(TK_PRINT);
    } else {
        for (size_t i = 0; i < sizeof(Keywords) / sizeof(Keywords[0]); ++i) {
            if (strcmp(word, Keywords[i].str) == 0) {
                token = make_token(Keywords[i].type);
                free(word);
                return token;
            }
        }
        token = make_token(TK_IDENTIFIER);
        token.value.string = word;
        return token;
    }
    free(word);
    return token;
}

static Token scan_number(olo_Lexer *ls) {
    char *text = NULL;
    size_t length = 0, capacity = 0;
    bool has_decimal = false;
    while (isdigit((unsigned char)ls->current_char) ||
           (ls->current_char == '.' && !has_decimal)) {
        if (ls->current_char == '.') {
            has_decimal = true;
        }
        if (!append_char(&text, &length, &capacity, (char)ls->current_char)) {
            free(text);
            advance_char(ls);
            return make_token(TK_INVALID);
        }
        advance_char(ls);
    }

    if (!text || text[length - 1] == '.') {
        free(text);
        return make_token(TK_INVALID);
    }

    Token token;
    errno = 0;
    if (has_decimal) {
        char *end;
        double value = strtod(text, &end);
        if (errno == ERANGE || *end != '\0') {
            free(text);
            return make_token(TK_INVALID);
        }
        token = (Token){.type = TK_DEC_LIT, .value.decimal = value};
    } else {
        char *end;
        long long value = strtoll(text, &end, 10);
        if (errno == ERANGE || *end != '\0') {
            free(text);
            return make_token(TK_INVALID);
        }
        token = (Token){.type = TK_INT_LIT, .value.integer = (olo_i64)value};
    }
    free(text);
    return token;
}

static Token scan_word(olo_Lexer *ls) {
    char *word = NULL;
    size_t length = 0, capacity = 0;
    while (isalnum((unsigned char)ls->current_char) ||
           ls->current_char == '_') {
        if (!append_char(&word, &length, &capacity, (char)ls->current_char)) {
            free(word);
            advance_char(ls);
            return make_token(TK_INVALID);
        }
        advance_char(ls);
    }
    return token_from_word(word);
}

static Token scan_string(olo_Lexer *ls) {
    char *text = NULL;
    size_t length = 0, capacity = 0;
    advance_char(ls);
    while (ls->current_char != '"' && ls->current_char != EOF &&
           ls->current_char != '\n') {
        char value = (char)ls->current_char;
        if (value == '\\') {
            advance_char(ls);
            switch (ls->current_char) {
                case 'n': value = '\n'; break;
                case 't': value = '\t'; break;
                case '"': value = '"'; break;
                case '\\': value = '\\'; break;
                default:
                    free(text);
                    while (ls->current_char != '"' &&
                           ls->current_char != EOF &&
                           ls->current_char != '\n') {
                        advance_char(ls);
                    }
                    if (ls->current_char == '"') {
                        advance_char(ls);
                    }
                    return make_token(TK_INVALID);
            }
        }
        if (!append_char(&text, &length, &capacity, value)) {
            free(text);
            return make_token(TK_INVALID);
        }
        advance_char(ls);
    }
    if (ls->current_char != '"') {
        free(text);
        return make_token(TK_INVALID);
    }
    advance_char(ls);
    if (!text) {
        text = calloc(1, 1);
        if (!text) {
            return make_token(TK_INVALID);
        }
    }
    Token token = make_token(TK_STR_LIT);
    token.value.string = text;
    return token;
}

static Token make_invalid_char(int character) {
    Token token = make_token(TK_INVALID);
    token.value.string = malloc(2);
    if (token.value.string) {
        token.value.string[0] = (char)character;
        token.value.string[1] = '\0';
    }
    return token;
}

Token next_token(olo_Lexer *ls) {
    while (isspace((unsigned char)ls->current_char) &&
           ls->current_char != '\n') {
        advance_char(ls);
    }

    Token token;
    if (ls->current_char == '\n') {
        token = make_token(TK_NEWLINE);
        advance_char(ls);
        ++ls->line;
    } else if (ls->current_char == EOF) {
        token = make_token(TK_EOF);
    } else if (isdigit((unsigned char)ls->current_char)) {
        token = scan_number(ls);
    } else if (isalpha((unsigned char)ls->current_char) ||
               ls->current_char == '_') {
        token = scan_word(ls);
    } else if (ls->current_char == '"') {
        token = scan_string(ls);
    } else {
        int character = ls->current_char;
        advance_char(ls);
        switch (character) {
            case '+': token = make_token(TK_ADD); break;
            case '-': {
                if (ls->current_char == '>'){
                    advance_char(ls);
                    token = make_token(TK_ARROW);
                } else {
                token = make_token(TK_SUB);
                }
                break;
            }
            case '*': token = make_token(TK_MULT); break;
            case '/': token = make_token(TK_DIV); break;
            case '{': token = make_token(TK_LBRACE); break;
            case '}': token = make_token(TK_RBRACE); break;
            case '(': token = make_token(TK_LPAREN); break;
            case ')': token = make_token(TK_RPAREN); break;
            case ',': token = make_token(TK_COMMA); break;
            case ':': token = make_token(TK_COLON); break;
            case '!':
                if (ls->current_char == '=') {
                    advance_char(ls);
                    token = make_token(TK_NEQ);
                } else {
                    token = make_token(TK_NOT);
                }
                break;
            case '=':
                if (ls->current_char == '=') {
                    advance_char(ls);
                    token = make_token(TK_EQ_EQ);
                } else {
                    token = make_token(TK_EQ);
                }
                break;
            case '<':
                if (ls->current_char == '=') {
                    advance_char(ls);
                    token = make_token(TK_LESS_EQ);
                } else {
                    token = make_token(TK_LESS);
                }
                break;
            case '>':
                if (ls->current_char == '=') {
                    advance_char(ls);
                    token = make_token(TK_HIGHER_EQ);
                } else {
                    token = make_token(TK_HIGHER);
                }
                break;
            case '&':
                if (ls->current_char == '&') {
                    advance_char(ls);
                    token = make_token(TK_AND);
                } else {
                    token = make_invalid_char(character);
                }
                break;
            case '|':
                if (ls->current_char == '|') {
                    advance_char(ls);
                    token = make_token(TK_OR);
                } else {
                    token = make_invalid_char(character);
                }
                break;
            default:
                token = make_invalid_char(character);
                break;
        }
    }

    append_Token_da(&ls->tokens, token);
    return token;
}