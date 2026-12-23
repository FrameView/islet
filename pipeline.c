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



static uint8_t identifierConstant(Interpreter* I, Token* name) {
    return makeConstant(&I->compiler, OBJECT_VAL(copyString(&I->vm, name->start, name->length)));
}

static uint8_t parseVariable(Interpreter* I, const char* errorMsg) {
    consume(&I->compiler.parser, TKN_IDENTIFIER, errorMsg);

    declareVariable(&I->compiler);
    if (I->compiler.scopeDepth > 0) return 0;

    return identifierConstant(I, &I->compiler.parser.previous);
}

static void namedVariable(Interpreter* I, Token name, bool canAssign) {
    
    uint8_t getOp, setOp;
    int arg = resolveLocal(&I->compiler, &name);
    if (arg != -1) {
        getOp = OP_GET_LOCAL;
        setOp = OP_SET_LOCAL;
    } else {
        arg = identifierConstant(I, &name);
        getOp = OP_GET_GLOBAL;
        setOp = OP_SET_GLOBAL;
    }
    
    if (canAssign && match(&I->compiler.parser, TKN_EQUAL)) {
        expression(I);
        emitBytes(&I->compiler, setOp, (uint8_t)arg);
    } else {
        emitBytes(&I->compiler, getOp, (uint8_t)arg);
    }
}



//--------------------------------------- PREFIX EXPRESSIONS --------------------------------------
static void number(Interpreter* I, bool canAssign) {
    double val = strtod(I->compiler.parser.previous.start, NULL);
    emitConstant(&I->compiler, NUMBER_VAL(val));
}

static void grouping(Interpreter* I, bool canAssign) {
    expression(I);
    consume(&I->compiler.parser, TKN_RIGHT_PAREN, "Expect ')' after expression.");
}

static void unary(Interpreter* I, bool canAssign) {
    TokenType operatorType = I->compiler.parser.previous.type;

    parsePrecedence(I, PREC_UNARY);

    switch (operatorType) {
        case TKN_BANG:  emitByte(&I->compiler, OP_NOT); break;
        case TKN_MINUS: emitByte(&I->compiler, OP_NEGATE); break;
        default: return; 
    }
}

static void literal(Interpreter* I, bool canAssign) {
    switch (I->compiler.parser.previous.type) {
        case TKN_FALSE: emitByte(&I->compiler, OP_FALSE); break;
        case TKN_NULL:  emitByte(&I->compiler, OP_NULL); break;
        case TKN_TRUE:  emitByte(&I->compiler, OP_TRUE); break;
        default: return;
    }
}

static void string(Interpreter* I, bool canAssign) {
    emitConstant(&I->compiler, OBJECT_VAL(copyString(&I->vm, 
        I->compiler.parser.previous.start + 1, I->compiler.parser.previous.length - 2)));
}

static void variable(Interpreter* I, bool canAssign) {
    namedVariable(I, I->compiler.parser.previous, canAssign);
}
//-------------------------------------------------------------------------------------------------


//--------------------------------------- INFIX EXPRESSIONS ---------------------------------------
static void binary(Interpreter* I, bool canAssign) {
    TokenType operatorType = I->compiler.parser.previous.type;
    Rule* rule = getRule(operatorType);
    parsePrecedence(I, (Precedence)(rule->precedence + 1));

    switch (operatorType) {
        case TKN_BANG_EQUAL:    emitBytes(&I->compiler, OP_EQUAL, OP_NOT); break;
        case TKN_EQUAL_EQUAL:   emitByte(&I->compiler,  OP_EQUAL);         break;
        case TKN_GREATER:       emitByte(&I->compiler,  OP_GREATER);         break;
        case TKN_GREATER_EQUAL: emitBytes(&I->compiler, OP_LESS, OP_NOT); break;
        case TKN_LESS:          emitByte(&I->compiler,  OP_LESS);         break;
        case TKN_LESS_EQUAL:    emitBytes(&I->compiler, OP_GREATER, OP_NOT); break;
        case TKN_PLUS:          emitByte(&I->compiler,  OP_ADD);         break;
        case TKN_MINUS:         emitByte(&I->compiler,  OP_SUB);         break;
        case TKN_STAR:          emitByte(&I->compiler,  OP_MUL);         break;
        case TKN_SLASH:         emitByte(&I->compiler,  OP_DIV);         break;
        default: return;
    }
}
//-------------------------------------------------------------------------------------------------


static Rule rules[] = {
  [TKN_LEFT_PAREN]    = {grouping, NULL,   PREC_NONE},
  [TKN_RIGHT_PAREN]   = {NULL,     NULL,   PREC_NONE},
  [TKN_BLOCK_START]  = {NULL,     NULL,   PREC_NONE}, 
  [TKN_BLOCK_END] = {NULL,     NULL,   PREC_NONE},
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
    advance(&I->compiler.parser);

    ParseFn prefixRule = getRule(I->compiler.parser.previous.type)->prefix;
    if (prefixRule == NULL) {
        error(&I->compiler.parser, "Expect expression.");
        return;
    }

    bool canAssign = precedence <= PREC_ASSIGNMENT;
    prefixRule(I, canAssign);

    while (precedence <= getRule(I->compiler.parser.current.type)->precedence) {
        advance(&I->compiler.parser);
        ParseFn infixRule = getRule(I->compiler.parser.previous.type)->infix;
        infixRule(I, canAssign);
    }

    if (canAssign && match(&I->compiler.parser, TKN_EQUAL)) {
        error(&I->compiler.parser, "Invalid assignment target.");
    }
}

static void expression(Interpreter* I) {
    parsePrecedence(I, PREC_ASSIGNMENT);
}



static void printStatement(Interpreter* I) {
    expression(I);
    consume(&I->compiler.parser, TKN_SEMICOLON, "Expect ';' after value.");
    emitByte(&I->compiler, OP_ECHO);
}


static void block(Interpreter* I) {
    while (!check(&I->compiler.parser, TKN_BLOCK_END) && !check(&I->compiler.parser, TKN_EOF)) {
        declaration(I);
    }

    consume(&I->compiler.parser, TKN_BLOCK_END, "Expect ']' after block.");
}


static void expressionStatement(Interpreter* I) {
    expression(I);
    consume(&I->compiler.parser, TKN_SEMICOLON, "Expect ';' after expression.");
    emitByte(&I->compiler, OP_POP);
}

static void statement(Interpreter* I) {
    if (match(&I->compiler.parser, TKN_ECHO)) {
        printStatement(I);
    } else if (match(&I->compiler.parser, TKN_BLOCK_START)) {
        beginScope(&I->compiler);
        block(I);
        endScope(&I->compiler);
    } else {
        expressionStatement(I);
    }
}

static void varDeclaration(Interpreter* I) {
    uint8_t global = parseVariable(I, "Expect variable name.");

    if (match(&I->compiler.parser, TKN_EQUAL)) {
        expression(I);
    } else {
        emitByte(&I->compiler, OP_NULL);
    }
    consume(&I->compiler.parser, TKN_SEMICOLON, "Expect ';' after variable declaration.");

    defineVariable(&I->compiler, global);
}

static void declaration(Interpreter* I) {
    if (match(&I->compiler.parser, TKN_VAR)) {
        varDeclaration(I);
    } else {
        statement(I);
    }
    if (I->compiler.parser.panicMode) synchronize(&I->compiler.parser);
}




static bool compile(Interpreter* I) {
    advance(&I->compiler.parser);
    
    while (!match(&I->compiler.parser, TKN_EOF)) {
        declaration(I);
    }

    endCompiler(&I->compiler);
    return !I->compiler.parser.hadError;
}


InterpretResult interpret(Interpreter* I, const char* source) {
    initCompiler(&I->compiler, source);

    if (!compile(I)) {
        freeChunk(&I->compiler.chunk);
        return INTERPRET_COMPILE_ERROR;
    }

    I->vm.chunk = &I->compiler.chunk;
    I->vm.ip = I->vm.chunk->code;

    InterpretResult result = run(&I->vm);

    freeChunk(&I->compiler.chunk);
    return result;
}
