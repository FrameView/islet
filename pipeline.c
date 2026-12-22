#include "pipeline.h"


typedef enum {
    PREC_NONE,
    PREC_ASSIGNMENT,  // =
    PREC_OR,          // or
    PREC_AND,         // and
    PREC_EQUALITY,    // == !=
    PREC_COMPARISON,  // < > <= >=
    PREC_TERM,        // + -
    PREC_FACTOR,      // * /
    PREC_UNARY,       // ! -
    PREC_CALL,        // . ()
    PREC_PRIMARY
} Precedence;

typedef void (*ParseFn)(Interpreter* I, bool canAssign);

typedef struct {
    ParseFn prefix;
    ParseFn infix;
    Precedence precedence;
} Rule;

static void statement(Interpreter* I);
static void declaration(Interpreter* I);
static Rule* getRule(TokenType type);
static void expression(Interpreter* I);
static void parsePrecedence(Interpreter* I, Precedence precedence);


static void emitByte(Interpreter* I, uint8_t byte) {
    writeChunk(&I->chunk, byte, I->parser.previous.line);
}

static void emitBytes(Interpreter* I, uint8_t b1, uint8_t b2) {
    emitByte(I, b1);
    emitByte(I, b2);
}

static void emitReturn(Interpreter* I) {
    emitByte(I, OP_RETURN);
}

static void endCompiler(Interpreter* I) {
    emitReturn(I);
#ifdef DEBUG_PRINT_CODE
    if (!I->parser.hadError) {
        disassembleChunk(&I->chunk, "code");
    }
#endif
}



static uint8_t makeConstant(Interpreter* I, Value val) {
    int constant = addConstant(&I->chunk, val);
    if (constant > UINT8_MAX) {
        error(&I->parser, "Too many constants in one chunk.");
        return 0;
    }
    return (uint8_t)constant;
}

static void emitConstant(Interpreter* I, Value val) {
    emitBytes(I, OP_CONSTANT, makeConstant(I, val));
}

static uint8_t identifierConstant(Interpreter* I, Token* name) {
    return makeConstant(I, OBJECT_VAL(copyString(&I->vm, name->start, name->length)));
}

static uint8_t parseVariable(Interpreter* I, const char* errorMsg) {
    consume(&I->parser, TKN_IDENTIFIER, errorMsg);
    return identifierConstant(I, &I->parser.previous);
}

static void namedVariable(Interpreter* I, Token name, bool canAssign) {
    uint8_t arg = identifierConstant(I, &name);
    
    if (canAssign && match(&I->parser, TKN_EQUAL)) {
        expression(I);
        emitBytes(I, OP_SET_GLOBAL, arg);
    } else {
        emitBytes(I, OP_GET_GLOBAL, arg);
    }
}


//--------------------------------------- PREFIX EXPRESSIONS --------------------------------------
static void number(Interpreter* I, bool canAssign) {
    double val = strtod(I->parser.previous.start, NULL);
    emitConstant(I, NUMBER_VAL(val));
}

static void grouping(Interpreter* I, bool canAssign) {
    expression(I);
    consume(&I->parser, TKN_RIGHT_PAREN, "Expect ')' after expression.");
}

static void unary(Interpreter* I, bool canAssign) {
    TokenType operatorType = I->parser.previous.type;

    parsePrecedence(I, PREC_UNARY);

    switch (operatorType) {
        case TKN_BANG:  emitByte(I, OP_NOT); break;
        case TKN_MINUS: emitByte(I, OP_NEGATE); break;
        default: return; 
    }
}

static void literal(Interpreter* I, bool canAssign) {
    switch (I->parser.previous.type) {
        case TKN_FALSE: emitByte(I, OP_FALSE); break;
        case TKN_NULL:  emitByte(I, OP_NULL); break;
        case TKN_TRUE:  emitByte(I, OP_TRUE); break;
        default: return;
    }
}

static void string(Interpreter* I, bool canAssign) {
    emitConstant(I, OBJECT_VAL(copyString(&I->vm, 
        I->parser.previous.start + 1, I->parser.previous.length - 2)));
}

static void variable(Interpreter* I, bool canAssign) {
    namedVariable(I, I->parser.previous, canAssign);
}
//-------------------------------------------------------------------------------------------------


//--------------------------------------- INFIX EXPRESSIONS ---------------------------------------
static void binary(Interpreter* I, bool canAssign) {
    TokenType operatorType = I->parser.previous.type;
    Rule* rule = getRule(operatorType);
    parsePrecedence(I, (Precedence)(rule->precedence + 1));

    switch (operatorType) {
        case TKN_BANG_EQUAL:    emitBytes(I, OP_EQUAL, OP_NOT); break;
        case TKN_EQUAL_EQUAL:   emitByte(I,  OP_EQUAL);         break;
        case TKN_GREATER:       emitByte(I,  OP_GREATER);         break;
        case TKN_GREATER_EQUAL: emitBytes(I, OP_LESS, OP_NOT); break;
        case TKN_LESS:          emitByte(I,  OP_LESS);         break;
        case TKN_LESS_EQUAL:    emitBytes(I, OP_GREATER, OP_NOT); break;
        case TKN_PLUS:          emitByte(I,  OP_ADD);         break;
        case TKN_MINUS:         emitByte(I,  OP_SUB);         break;
        case TKN_STAR:          emitByte(I,  OP_MUL);         break;
        case TKN_SLASH:         emitByte(I,  OP_DIV);         break;
        default: return;
    }
}
//-------------------------------------------------------------------------------------------------


static Rule rules[] = {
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

static void parsePrecedence(Interpreter* I, Precedence precedence) {
    advance(&I->parser);

    ParseFn prefixRule = getRule(I->parser.previous.type)->prefix;
    if (prefixRule == NULL) {
        error(&I->parser, "Expect expression.");
        return;
    }

    bool canAssign = precedence <= PREC_ASSIGNMENT;
    prefixRule(I, canAssign);

    while (precedence <= getRule(I->parser.current.type)->precedence) {
        advance(&I->parser);
        ParseFn infixRule = getRule(I->parser.previous.type)->infix;
        infixRule(I, canAssign);
    }

    if (canAssign && match(&I->parser, TKN_EQUAL)) {
        error(&I->parser, "Invalid assignment target.");
    }
}

static void defineVariable(Interpreter* I, uint8_t global) {
    emitBytes(I, OP_DEF_GLOBAL, global);
}

static void expression(Interpreter* I) {
    parsePrecedence(I, PREC_ASSIGNMENT);
}

static void varDeclaration(Interpreter* I) {
    uint8_t global = parseVariable(I, "Expect variable name.");

    if (match(&I->parser, TKN_EQUAL)) {
        expression(I);
    } else {
        emitByte(I, OP_NULL);
    }
    consume(&I->parser, TKN_SEMICOLON, "Expect ';' after variable declaration.");

    defineVariable(I, global);
}

static void expressionStatement(Interpreter* I) {
    expression(I);
    consume(&I->parser, TKN_SEMICOLON, "Expect ';' after expression.");
    emitByte(I, OP_POP);
}

static void printStatement(Interpreter* I) {
    expression(I);
    consume(&I->parser, TKN_SEMICOLON, "Expect ';' after value.");
    emitByte(I, OP_ECHO);
}

static void declaration(Interpreter* I) {
    if (match(&I->parser, TKN_VAR)) {
        varDeclaration(I);
    } else {
        statement(I);
    }
    if (I->parser.panicMode) synchronize(&I->parser);
}

static void statement(Interpreter* I) {
    if (match(&I->parser, TKN_ECHO)) {
        printStatement(I);
    } else {
        expressionStatement(I);
    }
}


static bool compile(Interpreter* I, const char* source) {
    initParser(&I->parser, source);

    advance(&I->parser);
    
    while (!match(&I->parser, TKN_EOF)) {
        declaration(I);
    }

    endCompiler(I);
    return !I->parser.hadError;
}


InterpretResult interpret(Interpreter* I, const char* source) {
    initChunk(&I->chunk);

    if (!compile(I, source)) {
        freeChunk(&I->chunk);
        return INTERPRET_COMPILE_ERROR;
    }

    I->vm.chunk = &I->chunk;
    I->vm.ip = I->vm.chunk->code;

    InterpretResult result = run(&I->vm);

    freeChunk(&I->chunk);
    return result;
}
