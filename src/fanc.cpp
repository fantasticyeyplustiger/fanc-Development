#include "fanc.hpp"
//#include "chunk.hpp"
//#include "debug.hpp"
#include "vm.hpp"
#include <stdlib.h>
#include <string.h>
#include <cstdio>

#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>
#endif

static void repl(){
    char line[1024];

    for (;;){
        printf("> ");

        if (!fgets(line, sizeof(line), stdin)){
            printf("\n");
            break;
        }

        interpret(line);
    }
}

static char* readFile(const char* path){
    FILE* file = nullptr;
    
    errno_t err = fopen_s(&file, path, "rb");

    if (err != 0){
        fprintf(stderr, "Could not open file \"%s\".\n", path);
        exit(74);
    }

    // find file size
    fseek(file, 0L, SEEK_END);
    size_t fileSize = ftell(file);
    rewind(file);

    char* buffer = (char*)malloc(fileSize + 1);

    if (buffer == NULL) {
        fprintf(stderr, "Not enough memory to read \"%s\". What...?\n", path);
        exit(74);
    }

    size_t bytesRead = fread(buffer, sizeof(char), fileSize, file);

    if (bytesRead < fileSize){
        fprintf(stderr, "Could not read file \"%s\".\n", path);
        exit(74);
    }

    buffer[bytesRead] = '\0';

    fclose(file);
    return buffer;
}

static void runFile(const char* path){
    char* source = readFile(path);
    printf("Source Code: \n%s", source);
    InterpretResult result = interpret(source);
    free(source);

    if (result == INTERPRET_COMPILE_ERROR) exit(65);
    if (result == INTERPRET_RUNTIME_ERROR) exit(70);
}

int main(int argc, const char* argv[]){

    //#if defined(_WIN32) || defined(_WIN64)
    SetConsoleOutputCP(CP_UTF8);
    //#endif

    if (argc == 1){
        repl();
    }
    else if (argc == 2){
        runFile(argv[1]);
    }
    else{
        fprintf(stderr, "Usage: FanC [path]\n");
        exit(64);
    }

    //g++ fanc.cpp memory.cpp chunk.cpp debug.cpp value.cpp vm.cpp scanner.cpp compiler.cpp table.cpp fanc_common.hpp -o main

    //for (int i = 0; i < 10; i++){
    //    chunk.writeConstant(i * 3, 1);
    //}

    freeVM();

    return 0;
}
