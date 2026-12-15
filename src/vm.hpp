#ifndef fanc_vm
#define fanc_vm

#include "chunk.hpp"
#include "value.hpp"
#include "table.hpp"

#define STACK_MAX 65535

enum InterpretResult {
    INTERPRET_OK,
    INTERPRET_COMPILE_ERROR,
    INTERPRET_RUNTIME_ERROR
};

struct VM {
    Chunk* chunk = nullptr; // chunk currently being read
    uint8_t* ip = nullptr; // instruction pointer
    Value stack[STACK_MAX];
    Value* stackTop;
    Obj* objects = nullptr;
    Table strings;
    Table globals;

    VM() { stackTop = stack; }
    VM(Chunk* chunk, uint8_t* ip) : chunk(chunk), ip(ip) { stackTop = stack; }
};

extern VM vm;

void set(Value value);
void push(Value value);
Value pop();

InterpretResult interpret(const char* source);
InterpretResult run();

void freeVM();

#endif
