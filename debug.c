#include <stdio.h>

#include "debug.h"

void disassembleChunk(CK* ck, const char* name) {
    printf("== %s ==\n", name);

    for (int offset = 0; offset < ck->count;) {
        offset = disassembleInstruction(ck, offset);
    }
}

static int constantInstruction(const char* name, CK* ck, int offset) {
    uint8_t constant = ck->code[offset + 1];
    printf("%-16s %4d '", name, constant);
    printValue(ck->constants.values[constant]);
    printf("'\n");
    return offset + 2;
}

static int simpleInstruction(const char* name, int offset) {
    printf("%s\n", name);
    return offset + 1;
}

int disassembleInstruction(CK* ck, int offset) {
    printf("%04d ", offset);
    if (offset > 0 && ck->lines[offset] == ck->lines[offset - 1]) {
        printf("   | ");
    } else {
        printf("%4d ", ck->lines[offset]);
    }

    uint8_t instruction = ck->code[offset];
    switch (instruction) {
        case OP_CONSTANT:
            return constantInstruction("OP_CONSTANT", ck, offset);
        case OP_NULL:
            return simpleInstruction("OP_NULL", offset);
        case OP_TRUE:
            return simpleInstruction("OP_TRUE", offset);
        case OP_FALSE:
            return simpleInstruction("OP_FALSE", offset);
        case OP_POP:
            return simpleInstruction("OP_POP", offset);
        case OP_GET_GLOBAL:
            return constantInstruction("OP_GET_GLOBAL", ck, offset);
        case OP_DEF_GLOBAL:
            return constantInstruction("OP_DEF_GLOBAL", ck, offset);
        case OP_SET_GLOBAL:
            return constantInstruction("OP_SET_GLOBAL", ck, offset);
        case OP_EQUAL:
            return simpleInstruction("OP_EQUAL", offset);
        case OP_GREATER:
            return simpleInstruction("OP_GREATER", offset);
        case OP_LESS:
            return simpleInstruction("OP_LESS", offset);
        case OP_ADD:
            return simpleInstruction("OP_ADD", offset);
        case OP_SUB:
            return simpleInstruction("OP_SUB", offset);
        case OP_MUL:
            return simpleInstruction("OP_MUL", offset);
        case OP_DIV:
            return simpleInstruction("OP_DIV", offset);    
        case OP_NOT:
            return simpleInstruction("OP_NOT", offset);
        case OP_NEGATE:
            return simpleInstruction("OP_NEGATE", offset);
        case OP_ECHO:
            return simpleInstruction("OP_ECHO", offset);
        case OP_RETURN:
            return simpleInstruction("OP_RETURN", offset);
        default:
            printf("Unknown opcode %d\n", instruction);
            return offset + 1;  
    }
}