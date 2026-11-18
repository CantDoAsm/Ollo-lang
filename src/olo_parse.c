#include "olo_parse.h"
#include <stdio.h>
GEN_DA_IMPL(NodePtr, NodeList)

static void parse_advance(olo_Parser *parser) {
    parser->current = next_token(&parser->lexer);
}

bool init_parser(olo_Parser *parser, const char *source){
    if(!init_lexer_state(&parser->lexer, source)){
        return false;
    }
    parser->head = NULL;
    parse_advance(parser);
    return true;
}
void deinit_parser(olo_Parser *parser){
    deinit_lexer_state(&parser->lexer);
    
}
static olo_i32 precedence_for(TokenType type) {
    switch (type) {
        case TK_ADD:
        case TK_SUB:
            return 10;

        case TK_MULT:
        case TK_DIV:
            return 20;

        default:
            return 0;
    }
}
Node *make_node(NodeKind kind, Token token) {
    Node *node = calloc(1, sizeof(*node));
    if (!node) {
        return NULL;
    }
    node->kind = kind;
    node->token = token;
    return node;
}
Node *make_binary_node(Token op, Node *lhs, Node *rhs){
    Node *node = make_node(ND_BINARY, op);
    if (!node) {
        return NULL;
    }
    node->lhs = lhs;
    node->rhs = rhs;
    return node;
}
static Node *parse_expression(olo_Parser *parser, olo_i32 minimum_precedence);
static Node *parse_prefix(olo_Parser *parser) {
    if (parser->current.type == TK_INT_LIT) {
        Token token = parser->current;
        parse_advance(parser);
        return make_node(ND_INT, token);
    }
    if (parser->current.type == TK_LPAREN) {
        parse_advance(parser);
        Node *expression = parse_expression(parser, 0);
        if (!expression) {
            return NULL;
        }
        if (parser->current.type != TK_RPAREN) {
            free(expression);
            return NULL;
        }
        parse_advance(parser);
        return expression;
    }
    return NULL;

}

static Node *parse_expression(olo_Parser *parser, olo_i32 minimum_precedence) {
    Node *left = parse_prefix(parser);
    if (!left) {
        return NULL;
    }
    while (left) {
        olo_i32 precedence = precedence_for(parser->current.type);
        if (precedence == 0 || precedence < minimum_precedence){
            break;
        }
        Token op = parser->current;
        parse_advance(parser);
        Node *right = parse_expression(parser, precedence + 1);
        if (!right) {
            return NULL;
        }
        left = make_binary_node(op, left, right);
    }
    return left;
}

void parse_ast(olo_Parser *parser){
    parser->head = parse_expression(parser, 0);
}  