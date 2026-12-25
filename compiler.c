#include "compiler.h"

void initCompiler(Compiler* compiler, const char* source) {
    initChunk(&compiler->chunk);
    initParser(&compiler->parser, source);
    compiler->localCount = 0;
    compiler->scopeDepth = 0;
}

void emitByte(Compiler* compiler, uint8_t byte) {
    writeChunk(&compiler->chunk, byte, compiler->parser.previous.line);
}

void emitBytes(Compiler* compiler, uint8_t b1, uint8_t b2) {
    emitByte(compiler, b1);
    emitByte(compiler, b2);
}

void emitLoop(Compiler* compiler, int loopStart) {
    emitByte(compiler, OP_LOOP);

    int offset = compiler->chunk.count - loopStart + 2;
    //The +2 is to take into account the size of the OP_LOOP instruction’s own operands

    if (offset > UINT16_MAX) error(&compiler->parser, "Loop body too large.");

    emitByte(compiler, (offset >> 8) & 0xff);
    emitByte(compiler, offset & 0xff);
}

int emitJump(Compiler* compiler, uint8_t instruction) {
    emitByte(compiler, instruction);
    emitByte(compiler, 0xff);//
    emitByte(compiler, 0xff);//placeholder operand for the jump offset
    return compiler->chunk.count - 2;
    //returns the offset of the emitted instruction in the chunk
}

void patchJump(Compiler* compiler, int offset) {
    // -2 to adjust for the bytecode for the jump offset itself.
    int jump = compiler->chunk.count - offset - 2;

    if (jump > UINT16_MAX) {
        error(&compiler->parser, "Too much code to jump over.");
    }

    compiler->chunk.code[offset] = (jump >> 8) & 0xff;
    compiler->chunk.code[offset + 1] = jump & 0xff;
    //replaces the operand at the given location with the calculated jump offset
}

uint8_t makeConstant(Compiler* compiler, Value val) {
    int constant = addConstant(&compiler->chunk, val);
    if (constant > UINT8_MAX) {
        error(&compiler->parser, "Too many constants in one chunk.");
        return 0;
    }
    return (uint8_t)constant;
}

void emitConstant(Compiler* compiler, Value val) {
    emitBytes(compiler, OP_CONSTANT, makeConstant(compiler, val));
}

static bool identifiersEqual(Token* a, Token* b) {
    if (a->length != b->length) return false;
    return memcmp(a->start, b->start, a->length) == 0;
}

int resolveLocal(Compiler* compiler, Token* name) {
    for (int i = compiler->localCount - 1; i >= 0; i--) {
        Local* local = &compiler->locals[i];
        if (identifiersEqual(name, &local->name)) {
            if (local->depth == -1) {
                error(&compiler->parser, "Can't read local variable in its own initializer.");
            }
            return i;
        }
    }
    return -1;
}

static void addLocal(Compiler* compiler, Token name) {
    if (compiler->localCount == UINT8_COUNT) {
        error(&compiler->parser, "Too many local variables in function.");
        return;
    }

    Local* local = &compiler->locals[compiler->localCount++];
    local->name = name;
    local->depth = -1;
}

void declareVariable(Compiler* compiler) {
    if (compiler->scopeDepth == 0) return;

    Token* name = &compiler->parser.previous;

    for (int i = compiler->localCount - 1; i >= 0; i--) {
        Local* local = &compiler->locals[i];
        if (local->depth != -1 && local->depth < compiler->scopeDepth) {
            break; 
        }

        if (identifiersEqual(name, &local->name)) {
            error(&compiler->parser, "Already a variable with this name in this scope.");
        }
    }
    addLocal(compiler, *name);
}

static void markInitialized(Compiler* compiler) {
    compiler->locals[compiler->localCount - 1].depth = compiler->scopeDepth;
}

void defineVariable(Compiler* compiler, uint8_t global) {
    if (compiler->scopeDepth > 0) {
        markInitialized(compiler);
        return;
    }

    emitBytes(compiler, OP_DEF_GLOBAL, global);
}

void beginScope(Compiler* compiler) {
    compiler->scopeDepth++;
}

void endScope(Compiler* compiler) {
    compiler->scopeDepth--;

    while (compiler->localCount > 0 &&
           compiler->locals[compiler->localCount - 1].depth > compiler->scopeDepth) {
        emitByte(compiler, OP_POP);
        compiler->localCount--;
    }
}

static void emitReturn(Compiler* compiler) {
    emitByte(compiler, OP_RETURN);
}

void endCompiler(Compiler* compiler) {
    emitReturn(compiler);
#ifdef DEBUG_PRINT_CODE
    if (!compiler->parser.hadError) {
        disassembleChunk(&compiler->chunk, "code");
    }
#endif
}