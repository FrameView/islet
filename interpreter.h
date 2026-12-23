#ifndef islet_interpreter_h
#define islet_interpreter_h

#include "compiler.h"
#include "object.h"

typedef struct {
    Compiler compiler;
    VM vm;
} Interpreter;

#endif