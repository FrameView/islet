//islet birth date: 19/11/2026

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compiler.h"

static void repl(Interpreter* I) {
    char line[1024];
    for (;;) {
        printf("> ");
        if (!fgets(line, sizeof(line), stdin)) {
            printf("\n");
            break;
        }
        interpret(I, line);
    }
}

static char* readFile(const char* path) {
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        fprintf(stderr, "Could not open file \"%s\".\n", path);
        exit(74);
    }

    fseek(file, 0L, SEEK_END);
    size_t fileSize = ftell(file);
    rewind(file);

    char* buffer = (char*)malloc(fileSize + 1);
    if (buffer == NULL) {
        fprintf(stderr, "Not enough memory to read \"%s\".\n", path);
        exit(74);
    }

    size_t bytesRead = fread(buffer, sizeof(char), fileSize, file);
    if (bytesRead < fileSize) {
        fprintf(stderr, "Could not read file \"%s\".\n", path);
        exit(74);
    }

    buffer[bytesRead] = '\0';
    fclose(file);
    return buffer;
}

static void runFile(Interpreter* I, const char* path) {
    char* source = readFile(path);
    InterpretResult result = interpret(I, source);
    free(source);

    if (result == INTERPRET_COMPILE_ERROR) exit(65);
    if (result == INTERPRET_RUNTIME_ERROR) exit(70);
}

int main(int argc, const char* argv[]) {
    Interpreter I;
    initVirtualMachine(&I.vm);

    if (argc == 1) {
        repl(&I);
    } else if (argc == 2) {
        runFile(&I, argv[1]);
    } else {
        fprintf(stderr, "Usage: neptunium [path]\n");
        exit(64);
    }

    freeVirtualMachine(&I.vm);
    return 0;
}