#include "parser.h"

void initParser(Parser* parser, const char* source) {
    initScanner(&parser->scanner, source);
    parser->hadError = false;
    parser->panicMode = false;
}

static void errorAt(Parser* parser, Token* tkn, const char* msg) {
    if (parser->panicMode) return;
    parser->panicMode = true;
    fprintf(stderr, "[line %d] Error", tkn->line);

    if (tkn->type == TKN_EOF) {
        fprintf(stderr, " at end");
    } else if (tkn->type == TKN_ERR) {
        
    } else {
        fprintf(stderr, " at '%.*s'", tkn->length, tkn->start);
    }

    fprintf(stderr, ": %s\n", msg);
    parser->hadError = true;
}

void error(Parser* parser, const char* msg) {
    errorAt(parser, &parser->previous, msg);
}

static void errorAtCurrent(Parser* parser, const char* msg) {
    errorAt(parser, &parser->current, msg);
}

void advance(Parser* parser) {
    parser->previous = parser->current;

    for (;;) {
        parser->current = scanToken(&parser->scanner);
        if (parser->current.type != TKN_ERR) break;

        errorAtCurrent(parser, parser->current.start);
    }
}

void consume(Parser* parser, TokenType type, const char* msg) {
    if (parser->current.type == type) {
        advance(parser);
        return;
    }

    errorAtCurrent(parser, msg);
}

static bool check(Parser* parser, TokenType type) {
    return parser->current.type == type;
}

bool match(Parser* parser, TokenType type) {
    if (!check(parser, type)) return false;
    advance(parser);
    return true;
}

void synchronize(Parser* parser) {
    parser->panicMode = false;

    while (parser->current.type != TKN_EOF) {
        if (parser->previous.type == TKN_SEMICOLON) return;
        switch (parser->current.type) {
            case TKN_OBJ:
            case TKN_FN:
            case TKN_VAR:
            case TKN_FOR:
            case TKN_IF:
            case TKN_WHILE:
            case TKN_UNTIL:
            case TKN_ECHO:
            case TKN_RET:
                return;

            default:
                ; // Do nothing.
        }

        advance(parser);
    }
}