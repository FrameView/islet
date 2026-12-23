#ifndef islet_parser_h
#define islet_parser_h

#include "scanner.h"

typedef struct {
    Scanner scanner;
    Token current;
    Token previous;
    bool hadError;
    bool panicMode;
} Parser;

void initParser(Parser* parser, const char* source);
void error(Parser* parser, const char* msg);
void advance(Parser* parser);
void consume(Parser* parser, TokenType type, const char* msg);
bool check(Parser* parser, TokenType type);
bool match(Parser* parser, TokenType type);
void synchronize(Parser* parser);

#endif