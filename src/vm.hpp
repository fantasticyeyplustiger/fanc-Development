#ifndef fanc_vm
#define fanc_vm

#include "fanc_common.hpp"
#include "chunk.hpp"
#include "value.hpp"
#include "table.hpp"

#define STACK_MAX 65535

#define FRAMES_MAX 256

enum InterpretResult {
    INTERPRET_OK,
    INTERPRET_COMPILE_ERROR,
    INTERPRET_RUNTIME_ERROR
};

struct CallFrame {
    ObjFunction* function;
    uint8_t* ip; // instruction pointer currently being read
    Value* slots;
};

struct VM {
    CallFrame frames[FRAMES_MAX];
    uint32_t frameCount = 0;

    Value stack[STACK_MAX];
    Value* stackTop;
    Obj* objects = nullptr;
    Table strings;
    Table globals;

    VM() { stackTop = stack; }
};

extern VM vm;

void set(Value value);
void push(Value value);
Value pop();

InterpretResult interpret(const char* source);
InterpretResult run();

void freeVM();

#endif
