#ifndef islet_interpreter_h
#define islet_interpreter_h

#include "vm.h"     //contains VM and Chunk structs
#include "scanner.h"//contains Scanner and Parser structs

typedef struct {
    VM vm;
    Chunk chunk;
    Scanner scanner;
    Parser parser;
} Interpreter;

#endif