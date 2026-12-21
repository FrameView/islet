#ifndef islet_scanner_h
#define islet_scanner_h

typedef enum {
    // Single-character tokens.
    TKN_LEFT_PAREN, TKN_RIGHT_PAREN,
    TKN_LEFT_BRACKET, TKN_RIGHT_BRACKET,
    TKN_COMMA, TKN_DOT, TKN_MINUS, TKN_PLUS,
    TKN_SEMICOLON, TKN_SLASH, TKN_STAR,
    // One or two character tokens.
    TKN_BANG, TKN_BANG_EQUAL,
    TKN_EQUAL, TKN_EQUAL_EQUAL,
    TKN_GREATER, TKN_GREATER_EQUAL,
    TKN_LESS, TKN_LESS_EQUAL,
    // Literals.
    TKN_IDENTIFIER, TKN_STRING, TKN_NUMBER,
    // Keywords.
    TKN_AND, 
    TKN_BASE, 
    TKN_ECHO, TKN_ELSE, 
    TKN_FALSE, TKN_FN, TKN_FOR,  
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

typedef struct {
    const char* start;
    const char* current;
    int line;
} Scanner;

typedef struct {
    Token current;
    Token previous;
    bool hadError;
    bool panicMode;
} Parser;

void initScanner(Scanner* scanner, const char* source);
Token scanToken(Scanner* scanner);

#endif