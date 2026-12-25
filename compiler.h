#ifndef islet_compiler_h
#define islet_compiler_h

#include "parser.h"

typedef struct {
  Token name;
  int8_t depth;
} Local;

typedef struct {
    Parser parser;
    Chunk chunk;
    Local locals[UINT8_COUNT];
    int localCount;
    int8_t scopeDepth;
} Compiler;

void initCompiler(Compiler* compiler, const char* source);
void emitByte(Compiler* compiler, uint8_t byte);
void emitBytes(Compiler* compiler, uint8_t b1, uint8_t b2);
void emitLoop(Compiler* compiler, int loopStart);
int emitJump(Compiler* compiler, uint8_t instruction);
void patchJump(Compiler* compiler, int offset);
uint8_t makeConstant(Compiler* compiler, Value val);
void emitConstant(Compiler* compiler, Value val);
int resolveLocal(Compiler* compiler, Token* name);
void declareVariable(Compiler* compiler);
void defineVariable(Compiler* compiler, uint8_t global);
void beginScope(Compiler* compiler);
void endScope(Compiler* compiler);
void endCompiler(Compiler* compiler);

#endif