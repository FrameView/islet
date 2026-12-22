#ifndef islet_interpreter_h
#define islet_interpreter_h

#include "parser.h"
#include "object.h"

typedef struct {
    VM vm;
    Chunk chunk;
    Parser parser;
} Interpreter;

#endif