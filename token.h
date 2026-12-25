#ifndef islet_token_h
#define islet_token_h

#include "chunk.h"

typedef enum {
    // Single-character tokens.
    TKN_LEFT_PAREN, TKN_RIGHT_PAREN,
    TKN_BLOCK_START, TKN_BLOCK_END,
    TKN_COMMA, TKN_DOT, TKN_MINUS, TKN_PLUS,
    TKN_SEMICOLON, TKN_SLASH, TKN_STAR,
    TKN_BANG, TKN_EQUAL, TKN_GREATER, TKN_LESS, 
    // Two character tokens.
    TKN_INCREMENT, TKN_DECREMENT, 
    TKN_BANG_EQUAL,
    TKN_EQUAL_EQUAL,
    TKN_GREATER_EQUAL,
    TKN_LESS_EQUAL,
    // Literals.
    TKN_IDENTIFIER, TKN_STRING, TKN_NUMBER,
    // Keywords.
    TKN_AND, 
    TKN_BASE, 
    TKN_ECHO, TKN_ELSE, 
    TKN_FALSE, TKN_FN, TKN_FOR,  
    TKN_GOTO,
    TKN_IF, 
    TKN_NULL, 
    TKN_OBJ, TKN_OR,
    TKN_RET, 
    TKN_THIS, TKN_TRUE,
    TKN_UNTIL, 
    TKN_VAR, 
    TKN_WHILE,
    // Error , End Of File
    TKN_ERR, TKN_EOF
} TokenType;

typedef struct {
    TokenType type;
    const char* start;
    int length;
    int line;
} Token;

#endif