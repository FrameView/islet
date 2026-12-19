#include <stdio.h>
#include <stdlib.h>

#include "compiler.h"
#include "object.h"

#ifdef DEBUG_PRINT_CODE
#include "debug.h"
#endif

//----------------------------------------- CURRENT CHUNK -----------------------------------------
CK* compilingChunk;

static CK* currentChunk() {
    return compilingChunk;
}
//-------------------------------------------------------------------------------------------------


//----------------------------------------- SYNTAX ERRORS -----------------------------------------
static void errorAt(PR* pr, Token* tkn, const char* msg) {
    if (pr->panicMode) return;
    pr->panicMode = true;
    fprintf(stderr, "[line %d] Error", tkn->line);

    if (tkn->type == TKN_EOF) {
        fprintf(stderr, " at end");
    } else if (tkn->type == TKN_ERR) {
        
    } else {
        fprintf(stderr, " at '%.*s'", tkn->length, tkn->start);
    }

    fprintf(stderr, ": %s\n", msg);
    pr->hadError = true;
}

static void error(PR* pr, const char* msg) {
    errorAt(pr, &pr->previous, msg);
}

static void errorAtCurrent(PR* pr, const char* msg) {
    errorAt(pr, &pr->current, msg);
}
//-------------------------------------------------------------------------------------------------


//---------------------------------------- PARSING TOKENS -----------------------------------------
static void advance(SR* sr, PR* pr) {
    pr->previous = pr->current;

    for (;;) {
        pr->current = scanToken(sr);
        if (pr->current.type != TKN_ERR) break;

        errorAtCurrent(pr, pr->current.start);
    }
}

static void consume(SR* sr, PR* pr, TokenType type, const char* msg) {
    if (pr->current.type == type) {
        advance(sr, pr);
        return;
    }

    errorAtCurrent(pr, msg);
}

static bool check(PR* pr, TokenType type) {
    return pr->current.type == type;
}

static bool match(SR* sr, PR* pr, TokenType type) {
    if (!check(pr, type)) return false;
    advance(sr, pr);
    return true;
}
//-------------------------------------------------------------------------------------------------


//--------------------------------------- EMITTING BYTECODE ---------------------------------------
static void emitByte(PR* pr, uint8_t byte) {
    writeChunk(currentChunk(), byte, pr->previous.line);
}

static void emitBytes(PR* pr, uint8_t b1, uint8_t b2) {
    emitByte(pr, b1);
    emitByte(pr, b2);
}

static void emitReturn(PR* pr) {
    emitByte(pr, OP_RETURN);
}

static void endCompiler(PR* pr) {
    emitReturn(pr);
#ifdef DEBUG_PRINT_CODE
    if (!pr->hadError) {
        disassembleChunk(currentChunk(), "code");
    }
#endif
}
//-------------------------------------------------------------------------------------------------


//-------------------------------------- FORWARD DECLARATIONS -------------------------------------
static void statement(VM* vm, SR* sr, PR* pr);
static void declaration(VM* vm, SR* sr, PR* pr);
static Rule* getRule(TokenType type);
static void expression(VM* vm, SR* sr, PR* pr);
static void parsePrecedence(VM* vm, SR* sr, PR* pr, Precedence precedence);
//-------------------------------------------------------------------------------------------------


//---------------------------------------- HELPER FUNCTIONS ---------------------------------------
static uint8_t makeConstant(PR* pr, Value val) {
    int constant = addConstant(currentChunk(), val);
    if (constant > UINT8_MAX) {
        error(pr, "Too many constants in one chunk.");
        return 0;
    }
    return (uint8_t)constant;
}

static void emitConstant(PR* pr, Value val) {
    emitBytes(pr, OP_CONSTANT, makeConstant(pr, val));
}

static uint8_t identifierConstant(VM* vm, PR* pr, Token* name) {
    return makeConstant(pr, OBJECT_VAL(copyString(vm, name->start, name->length)));
}

static uint8_t parseVariable(VM* vm, SR* sr, PR* pr, const char* errorMsg) {
    consume(sr, pr, TKN_IDENTIFIER, errorMsg);
    return identifierConstant(vm, pr, &pr->previous);
}

static void namedVariable(VM* vm, SR* sr, PR* pr, Token name, bool canAssign) {
    uint8_t arg = identifierConstant(vm, pr, &name);
    
    if (canAssign && match(sr, pr, TKN_EQUAL)) {
        expression(vm, sr, pr);
        emitBytes(pr, OP_SET_GLOBAL, arg);
    } else {
        emitBytes(pr, OP_GET_GLOBAL, arg);
    }
}
//-------------------------------------------------------------------------------------------------


//--------------------------------------- PREFIX EXPRESSIONS --------------------------------------
static void number(VM* vm, SR* sr, PR* pr, bool canAssign) {
    double val = strtod(pr->previous.start, NULL);
    emitConstant(pr, NUMBER_VAL(val));
}

static void grouping(VM* vm, SR* sr, PR* pr, bool canAssign) {
    expression(vm, sr, pr);
    consume(sr, pr, TKN_RIGHT_PAREN, "Expect ')' after expression.");
}

static void unary(VM* vm, SR* sr, PR* pr, bool canAssign) {
    TokenType operatorType = pr->previous.type;

    parsePrecedence(vm, sr, pr, PREC_UNARY);

    switch (operatorType) {
        case TKN_BANG:  emitByte(pr, OP_NOT); break;
        case TKN_MINUS: emitByte(pr, OP_NEGATE); break;
        default: return; 
    }
}

static void literal(VM* vm, SR* sr, PR* pr, bool canAssign) {
    switch (pr->previous.type) {
        case TKN_FALSE: emitByte(pr, OP_FALSE); break;
        case TKN_NULL:  emitByte(pr, OP_NULL); break;
        case TKN_TRUE:  emitByte(pr, OP_TRUE); break;
        default: return;
    }
}

static void string(VM* vm, SR* sr, PR* pr, bool canAssign) {
    emitConstant(pr, OBJECT_VAL(copyString(vm, 
        pr->previous.start + 1, pr->previous.length - 2)));
}

static void variable(VM* vm, SR* sr, PR* pr, bool canAssign) {
    namedVariable(vm, sr, pr, pr->previous, canAssign);
}
//-------------------------------------------------------------------------------------------------


//--------------------------------------- INFIX EXPRESSIONS ---------------------------------------
static void binary(VM* vm, SR* sr, PR* pr, bool canAssign) {
    TokenType operatorType = pr->previous.type;
    Rule* rule = getRule(operatorType);
    parsePrecedence(vm, sr, pr, (Precedence)(rule->precedence + 1));

    switch (operatorType) {
        case TKN_BANG_EQUAL:    emitBytes(pr, OP_EQUAL, OP_NOT); break;
        case TKN_EQUAL_EQUAL:   emitByte(pr,  OP_EQUAL);         break;
        case TKN_GREATER:       emitByte(pr,  OP_GREATER);         break;
        case TKN_GREATER_EQUAL: emitBytes(pr, OP_LESS, OP_NOT); break;
        case TKN_LESS:          emitByte(pr,  OP_LESS);         break;
        case TKN_LESS_EQUAL:    emitBytes(pr, OP_GREATER, OP_NOT); break;
        case TKN_PLUS:          emitByte(pr,  OP_ADD);         break;
        case TKN_MINUS:         emitByte(pr,  OP_SUB);         break;
        case TKN_STAR:          emitByte(pr,  OP_MUL);         break;
        case TKN_SLASH:         emitByte(pr,  OP_DIV);         break;
        default: return;
    }
}
//-------------------------------------------------------------------------------------------------


//--------------------------------------------- RULES ---------------------------------------------
Rule rules[] = {
  [TKN_LEFT_PAREN]    = {grouping, NULL,   PREC_NONE},
  [TKN_RIGHT_PAREN]   = {NULL,     NULL,   PREC_NONE},
  [TKN_LEFT_BRACKET]  = {NULL,     NULL,   PREC_NONE}, 
  [TKN_RIGHT_BRACKET] = {NULL,     NULL,   PREC_NONE},
  [TKN_COMMA]         = {NULL,     NULL,   PREC_NONE},
  [TKN_DOT]           = {NULL,     NULL,   PREC_NONE},
  [TKN_MINUS]         = {unary,    binary, PREC_TERM},
  [TKN_PLUS]          = {NULL,     binary, PREC_TERM},
  [TKN_SEMICOLON]     = {NULL,     NULL,   PREC_NONE},
  [TKN_SLASH]         = {NULL,     binary, PREC_FACTOR},
  [TKN_STAR]          = {NULL,     binary, PREC_FACTOR},
  [TKN_BANG]          = {unary,    NULL,   PREC_NONE},
  [TKN_BANG_EQUAL]    = {NULL,     binary, PREC_EQUALITY},
  [TKN_EQUAL]         = {NULL,     NULL,   PREC_NONE},
  [TKN_EQUAL_EQUAL]   = {NULL,     binary, PREC_EQUALITY},
  [TKN_GREATER]       = {NULL,     binary, PREC_COMPARISON},
  [TKN_GREATER_EQUAL] = {NULL,     binary, PREC_COMPARISON},
  [TKN_LESS]          = {NULL,     binary, PREC_COMPARISON},
  [TKN_LESS_EQUAL]    = {NULL,     binary, PREC_COMPARISON},
  [TKN_IDENTIFIER]    = {variable, NULL,   PREC_NONE},
  [TKN_STRING]        = {string,   NULL,   PREC_NONE},
  [TKN_NUMBER]        = {number,   NULL,   PREC_NONE},
  [TKN_AND]           = {NULL,     NULL,   PREC_NONE},
  [TKN_BASE]          = {NULL,     NULL,   PREC_NONE},
  [TKN_ECHO]          = {NULL,     NULL,   PREC_NONE},
  [TKN_ELSE]          = {NULL,     NULL,   PREC_NONE},
  [TKN_FALSE]         = {literal,  NULL,   PREC_NONE},
  [TKN_FN]            = {NULL,     NULL,   PREC_NONE},
  [TKN_FOR]           = {NULL,     NULL,   PREC_NONE},
  [TKN_IF]            = {NULL,     NULL,   PREC_NONE},
  [TKN_NULL]          = {literal,  NULL,   PREC_NONE},
  [TKN_OBJ]           = {NULL,     NULL,   PREC_NONE},
  [TKN_OR]            = {NULL,     NULL,   PREC_NONE},
  [TKN_RET]           = {NULL,     NULL,   PREC_NONE},
  [TKN_THIS]          = {NULL,     NULL,   PREC_NONE},
  [TKN_TRUE]          = {literal,  NULL,   PREC_NONE},
  [TKN_UNTIL]         = {NULL,     NULL,   PREC_NONE},
  [TKN_VAR]           = {NULL,     NULL,   PREC_NONE},
  [TKN_WHILE]         = {NULL,     NULL,   PREC_NONE},
  [TKN_ERR]           = {NULL,     NULL,   PREC_NONE},
  [TKN_EOF]           = {NULL,     NULL,   PREC_NONE},
};

static Rule* getRule(TokenType type) {
    return &rules[type];
}

static void parsePrecedence(VM* vm, SR* sr, PR* pr, Precedence precedence) {
    advance(sr, pr);

    ParseFn prefixRule = getRule(pr->previous.type)->prefix;
    if (prefixRule == NULL) {
        error(pr, "Expect expression.");
        return;
    }

    bool canAssign = precedence <= PREC_ASSIGNMENT;
    prefixRule(vm, sr, pr, canAssign);

    while (precedence <= getRule(pr->current.type)->precedence) {
        advance(sr, pr);
        ParseFn infixRule = getRule(pr->previous.type)->infix;
        infixRule(vm, sr, pr, canAssign);
    }

    if (canAssign && match(sr, pr, TKN_EQUAL)) {
        error(pr, "Invalid assignment target.");
    }
}

static void defineVariable(PR* pr, uint8_t global) {
    emitBytes(pr, OP_DEF_GLOBAL, global);
}

static void expression(VM* vm, SR* sr, PR* pr) {
    parsePrecedence(vm, sr, pr, PREC_ASSIGNMENT);
}

static void varDeclaration(VM* vm, SR* sr, PR* pr) {
    uint8_t global = parseVariable(vm, sr, pr, "Expect variable name.");

    if (match(sr, pr, TKN_EQUAL)) {
        expression(vm, sr, pr);
    } else {
        emitByte(pr, OP_NULL);
    }
    consume(sr, pr, TKN_SEMICOLON, "Expect ';' after variable declaration.");

    defineVariable(pr, global);
}

static void expressionStatement(VM* vm, SR* sr, PR* pr) {
    expression(vm, sr, pr);
    consume(sr, pr, TKN_SEMICOLON, "Expect ';' after expression.");
    emitByte(pr, OP_POP);
}

static void printStatement(VM* vm, SR* sr, PR* pr) {
    expression(vm, sr, pr);
    consume(sr, pr, TKN_SEMICOLON, "Expect ';' after value.");
    emitByte(pr, OP_ECHO);
}

static void synchronize(SR* sr, PR* pr) {
    pr->panicMode = false;

    while (pr->current.type != TKN_EOF) {
        if (pr->previous.type == TKN_SEMICOLON) return;
        switch (pr->current.type) {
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

        advance(sr, pr);
    }
}

static void declaration(VM* vm, SR* sr, PR* pr) {
    if (match(sr, pr, TKN_VAR)) {
        varDeclaration(vm, sr, pr);
    } else {
        statement(vm, sr, pr);
    }
    if (pr->panicMode) synchronize(sr, pr);
}

static void statement(VM* vm, SR* sr, PR* pr) {
    if (match(sr, pr, TKN_ECHO)) {
        printStatement(vm, sr, pr);
    } else {
        expressionStatement(vm, sr, pr);
    }
}
//-------------------------------------------------------------------------------------------------


//-------------------------------------------- COMPILER -------------------------------------------
bool compile(VM* vm, CK* ck, const char* source) {
    SR sr;
    initScanner(&sr, source);
    compilingChunk = ck;
    PR pr;
    pr.hadError = false;
    pr.panicMode = false;

    advance(&sr, &pr);
    
    while (!match(&sr, &pr, TKN_EOF)) {
        declaration(vm, &sr, &pr);
    }

    endCompiler(&pr);
    return !pr.hadError;
}
//-------------------------------------------------------------------------------------------------