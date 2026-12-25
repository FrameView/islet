#include "scanner.h"

void initScanner(Scanner* scanner, const char* source) {
    scanner->start = source;
    scanner->current = source;
    scanner->line = 1;
}

static bool isAlpha(char c) {
    return (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            c == '_';
}

static bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

static char peek(Scanner* scanner) {
    return *scanner->current;
}

static bool isAtEnd(Scanner* scanner) {
    return peek(scanner) == '\0';
}

static char peekNext(Scanner* scanner) {
    if (isAtEnd(scanner)) return '\0';
    return scanner->current[1];
}

static char advance(Scanner* scanner) {
    scanner->current++;
    return scanner->current[-1];
}

static bool match(Scanner* scanner, char expected) {
    if (isAtEnd(scanner)) return false;
    if (peek(scanner) != expected) return false;
    scanner->current++;
    return true;
}

static void skipWhitespace(Scanner* scanner) {
    for (;;) {
        char c = peek(scanner);
        switch (c) {
            case ' ':
            case '\r':
            case '\t':
                advance(scanner); break;
            case '\n':
                scanner->line++; advance(scanner); break;     
            case '/':
                if (peekNext(scanner) == '/') {
                    while (peek(scanner) != '\n' && !isAtEnd(scanner)) {
                        advance(scanner);
                    }
                } else {
                    return;
                }
                break;    
            default:
                return;    
        }
    }
} 

static Token makeToken(Scanner* scanner, TokenType type) {
    Token tkn;
    tkn.type = type;
    tkn.start = scanner->start;
    tkn.length = (int)(scanner->current - scanner->start);
    tkn.line = scanner->line;
    return tkn;
}

static Token errorToken(Scanner* scanner, const char* msg){
    Token tkn;
    tkn.type = TKN_ERR;
    tkn.start = msg;
    tkn.length = (int)strlen(msg);
    tkn.line = scanner->line;
    return tkn;
}

static Token string(Scanner* scanner) {
    while(peek(scanner) != '"' && !isAtEnd(scanner)) {
        if (peek(scanner) == '\n') scanner->line++;
        advance(scanner);
    }

    if (isAtEnd(scanner)) return errorToken(scanner, "Unterminated string.");

    advance(scanner);
    return makeToken(scanner, TKN_STRING);
}

static Token number(Scanner* scanner) {
    while (isDigit(peek(scanner))) advance(scanner);

    if (peek(scanner) == '.' && isDigit(peekNext(scanner))) {
        advance(scanner);
        while (isDigit(peek(scanner))) advance(scanner);
    }

    return makeToken(scanner, TKN_NUMBER);
}

static TokenType checkKeyword(Scanner* scanner, int start, int length,
                              const char* rest, TokenType type) {
    if (scanner->current - scanner->start == start + length &&
        memcmp(scanner->start + start, rest, length) == 0) {
        return type;
    }
    return TKN_IDENTIFIER;
}

static TokenType identifierType(Scanner* scanner) {
    switch (scanner->start[0]) {
        case 'a': return checkKeyword(scanner, 1, 2, "nd", TKN_AND);
        case 'b': return checkKeyword(scanner, 1, 3, "ase", TKN_BASE);
        case 'e':
            if (scanner->current - scanner->start > 1) {
                switch (scanner->start[1]) {
                    case 'c': return checkKeyword(scanner, 2, 2, "ho", TKN_ECHO);
                    case 'l': return checkKeyword(scanner, 2, 2, "se", TKN_ELSE);
                }
            }
            break;
        case 'f':
            if (scanner->current - scanner->start > 1) {
                switch (scanner->start[1]) {
                    case 'a': return checkKeyword(scanner, 2, 3, "lse", TKN_FALSE);
                    case 'n': return checkKeyword(scanner, 2, 0, "", TKN_FN);
                    case 'o': return checkKeyword(scanner, 2, 1, "r", TKN_FOR);
                }
            }
            break;
        case 'g': return checkKeyword(scanner, 1, 3, "oto", TKN_GOTO);    
        case 'i': return checkKeyword(scanner, 1, 1, "f", TKN_IF);
        case 'n': return checkKeyword(scanner, 1, 3, "ull", TKN_NULL);
        case 'o':
            if (scanner->current - scanner->start > 1) {
                switch (scanner->start[1]) {
                    case 'b': return checkKeyword(scanner, 2, 1, "j", TKN_OBJ);
                    case 'r': return checkKeyword(scanner, 2, 0, "", TKN_OR);
                }
            }
            break;
        case 'r': return checkKeyword(scanner, 1, 2, "et", TKN_RET);
        case 't':
            if (scanner->current - scanner->start > 1) {
                switch (scanner->start[1]) {
                    case 'h': return checkKeyword(scanner, 2, 2, "is", TKN_THIS);
                    case 'r': return checkKeyword(scanner, 2, 2, "ue", TKN_TRUE);
                }
            }
            break;
        case 'u': return checkKeyword(scanner, 1, 4, "ntil", TKN_UNTIL);    
        case 'v': return checkKeyword(scanner, 1, 2, "ar", TKN_VAR);
        case 'w': return checkKeyword(scanner, 1, 4, "hile", TKN_WHILE);
    }
    return TKN_IDENTIFIER;
}

static Token identifier(Scanner* scanner) {
    while (isAlpha(peek(scanner)) || isDigit(peek(scanner))) advance(scanner);
    return makeToken(scanner, identifierType(scanner));
}

Token scanToken(Scanner* scanner) {
    skipWhitespace(scanner);
    scanner->start = scanner->current;
    if (isAtEnd(scanner)) return makeToken(scanner, TKN_EOF);

    char c = advance(scanner);
    if (isAlpha(c)) return identifier(scanner);
    if (isDigit(c)) return number(scanner);

    switch (c) {
        case '(': return makeToken(scanner, TKN_LEFT_PAREN);
        case ')': return makeToken(scanner, TKN_RIGHT_PAREN);
        case '{': return makeToken(scanner, TKN_BLOCK_START);
        case '}': return makeToken(scanner, TKN_BLOCK_END);
        case ';': return makeToken(scanner, TKN_SEMICOLON);
        case ',': return makeToken(scanner, TKN_COMMA);
        case '.': return makeToken(scanner, TKN_DOT);
        case '-': return makeToken(scanner, 
            match(scanner, '-') ? TKN_DECREMENT : TKN_MINUS);
        case '+': return makeToken(scanner, 
            match(scanner, '+') ? TKN_INCREMENT : TKN_PLUS);
        case '/': return makeToken(scanner, TKN_SLASH);
        case '*': return makeToken(scanner, TKN_STAR);
        case '!': return makeToken(scanner, 
            match(scanner, '=') ? TKN_BANG_EQUAL : TKN_BANG);
        case '=': return makeToken(scanner, 
            match(scanner, '=') ? TKN_EQUAL_EQUAL : TKN_EQUAL);
        case '<': return makeToken(scanner, 
            match(scanner, '=') ? TKN_LESS_EQUAL : TKN_LESS);
        case '>': return makeToken(scanner, 
            match(scanner, '=') ? TKN_GREATER_EQUAL : TKN_GREATER);
        case '"': return string(scanner);    
    }

    return errorToken(scanner, "Unexpected character.");
}