#include "object.h"

static void resetStack(VM* vm) {
    vm->stackTop = vm->stack;
}

static void runtimeError(VM* vm, const char* format, ...) {
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputs("\n", stderr);

    size_t instruction = vm->ip - vm->chunk->code - 1;
    int line = vm->chunk->lines[instruction];
    fprintf(stderr, "[line %d] in script\n", line);
    resetStack(vm);
}

void initVirtualMachine(VM* vm) {
    resetStack(vm);
    vm->objects = NULL;

    initHashTable(&vm->globals);
    initHashTable(&vm->strings);
}

static void freeObject(Object* object) {
    switch (object->type) {
        case OBJ_STRING: 
            ObjString* string = (ObjString*)object;
            FREE_ARRAY(char, string->chars, string->length + 1);
            FREE(ObjString, object);
            break;
    }
}

static void freeObjects(VM* vm) {
    Object* object = vm->objects;
    while (object != NULL) {
        Object* next = object->next;
        freeObject(object);
        object = next;
    }
}

void freeVirtualMachine(VM* vm) {
    freeHashTable(&vm->globals);
    freeHashTable(&vm->strings);
    freeObjects(vm);
}

static Value peek(VM* vm, int distance) {
    return vm->stackTop[-1 - distance];
}

static bool isFalsey(Value val) {
    return IS_NULL(val) || (IS_BOOL(val) && !AS_BOOL(val));
}

static void concatenate(VM* vm) {
    ObjString* b = AS_STRING(pop(vm));
    ObjString* a = AS_STRING(pop(vm));

    int length = a->length + b->length;
    char* chars = ALLOCATE(char, length + 1);
    memcpy(chars, a->chars, a->length);
    memcpy(chars + a->length, b->chars, b->length);
    chars[length] = '\0';

    ObjString* result = takeString(vm, chars, length);
    push(vm, OBJECT_VAL(result));
}

InterpretResult run(VM* vm) {
    #define READ_BYTE() (*vm->ip++)
    #define READ_WORD() \
            (vm->ip += 2, (uint16_t)((vm->ip[-2] << 8) | vm->ip[-1]))
    //takes the next two bytes from the chunk and builds a 16-bit unsigned integer out of them        
    #define READ_CONSTANT() (vm->chunk->constants.values[READ_BYTE()])
    #define READ_STRING() AS_STRING(READ_CONSTANT())
    #define BINARY_OP(valueType, op) \
            do { \
                if (!IS_NUMBER(peek(vm, 0)) || !IS_NUMBER(peek(vm, 1))) { \
                    runtimeError(vm, "Operands must be numbers."); \
                    return INTERPRET_RUNTIME_ERROR; \
                } \
                double b = AS_NUMBER(pop(vm)); \
                double a = AS_NUMBER(pop(vm)); \
                push(vm, valueType(a op b)); \
            } while (false)

    for (;;) {
        #ifdef DEBUG_TRACE_EXECUTION
            printf("          ");
            for (Value* slot = vm->stack; slot < vm->stackTop; slot++) {
                printf("[ ");
                printValue(*slot);
                printf(" ]");
            }
            printf("\n");
            disassembleInstruction(vm->chunk, (int)(vm->ip - vm->chunk->code));
        #endif    

        uint8_t instruction;
        switch (instruction = READ_BYTE()) {

            case OP_CONSTANT: { 
                Value constant = READ_CONSTANT();
                push(vm, constant);
                break;
            }
            case OP_NULL:  push(vm, NULL_VAL);        break;
            case OP_TRUE:  push(vm, BOOL_VAL(true));  break;
            case OP_FALSE: push(vm, BOOL_VAL(false)); break;
            case OP_POP:   pop(vm);                   break;
            case OP_GET_LOCAL: {
                uint8_t slot = READ_BYTE();
                push(vm, vm->stack[slot]); 
                break;
            }
            case OP_SET_LOCAL: {
                uint8_t slot = READ_BYTE();
                vm->stack[slot] = peek(vm, 0);
                break;
            }
            case OP_GET_GLOBAL: {
                ObjString* name = READ_STRING();
                Value val;
                if (!hashTableGet(&vm->globals, name, &val)) {
                    runtimeError(vm, "Undefined variable '%s'.", name->chars);
                    return INTERPRET_RUNTIME_ERROR;
                }
                push(vm, val);
                break;
            }
            case OP_DEF_GLOBAL: {
                ObjString* name = READ_STRING();
                hashTableSet(&vm->globals, name, peek(vm, 0));
                pop(vm);
                break;
            }    
            case OP_SET_GLOBAL: {
                ObjString* name = READ_STRING();
                if (hashTableSet(&vm->globals, name, peek(vm, 0))) {
                    hashTableDel(&vm->globals, name); 
                    runtimeError(vm, "Undefined variable '%s'.", name->chars);
                    return INTERPRET_RUNTIME_ERROR;
                }
                break;
            }
            case OP_EQUAL: { 
                Value b = pop(vm);
                Value a = pop(vm);
                push(vm, BOOL_VAL(valuesEqual(a, b)));
                break;
            }
            case OP_GREATER: BINARY_OP(BOOL_VAL,   >);  break;
            case OP_LESS:    BINARY_OP(BOOL_VAL,   <);  break;
            case OP_ADD: {
                if (IS_STRING(peek(vm, 0)) && IS_STRING(peek(vm, 1))) {
                    concatenate(vm);
                } else if (IS_NUMBER(peek(vm, 0)) && IS_NUMBER(peek(vm, 1))) {
                    double b = AS_NUMBER(pop(vm));
                    double a = AS_NUMBER(pop(vm));
                    push(vm, NUMBER_VAL(a + b));
                } else {
                    runtimeError(vm, "Operands must be two numbers or two strings.");
                    return INTERPRET_RUNTIME_ERROR;
                }
                break;
            }
            case OP_SUB: BINARY_OP(NUMBER_VAL, -); break;
            case OP_MUL: BINARY_OP(NUMBER_VAL, *); break;
            case OP_DIV: BINARY_OP(NUMBER_VAL, /); break;
            case OP_NOT: push(vm, BOOL_VAL(isFalsey(pop(vm)))); break;
            case OP_NEGATE: {
                if (!IS_NUMBER(peek(vm, 0))) {
                    runtimeError(vm, "Operand must be a number.");
                    return INTERPRET_RUNTIME_ERROR;
                }
                push(vm, NUMBER_VAL(-AS_NUMBER(pop(vm))));
                break;
            }
            case OP_ECHO: printValue(pop(vm)); printf("\n"); break;
            case OP_JUMP: {
                uint16_t offset = READ_WORD();
                vm->ip += offset;
                break;
            }
            case OP_JUMP_IF_FALSE: {
                uint16_t offset = READ_WORD();
                if (isFalsey(peek(vm, 0))) vm->ip += offset;
                break;
            }    
            case OP_JUMP_IF_TRUE: {
                uint16_t offset = READ_WORD();
                if (!isFalsey(peek(vm, 0))) vm->ip += offset;
                break;
            }    
            case OP_LOOP: {
                uint16_t offset = READ_WORD();
                vm->ip -= offset;
                break;
            }
            case OP_RETURN: return INTERPRET_OK;
        }
    }

    #undef READ_BYTE
    #undef READ_WORD
    #undef READ_CONSTANT
    #undef READ_STRING
    #undef BINARY_OP
}

void push(VM* vm, Value val) {
    *vm->stackTop = val;
    vm->stackTop++;
}

Value pop(VM* vm) {
    vm->stackTop--;
    return *vm->stackTop;
}
