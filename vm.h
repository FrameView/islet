#ifndef islet_vm_h
#define islet_vm_h

#include "chunk.h"
#include "htable.h"

#define STACK_MAX 256

typedef struct {
    CK* ck;
    uint8_t* ip;
    Value stack[STACK_MAX];
    Value* stackTop;
    HT globals;
    HT strings;
    Object* objects;
} VM;

typedef enum {
    INTERPRET_OK,
    INTERPRET_COMPILE_ERROR,
    INTERPRET_RUNTIME_ERROR
} InterpretResult;

void initVirtualMachine(VM* vm);
void freeVirtualMachine(VM* vm);
InterpretResult interpret(VM* vm, const char* source);
void push(VM* vm, Value val);
Value pop(VM* vm);

#endif