#include "chunk.hpp"
#include "fanc_common.hpp"
#include "value.hpp"
#include "debug.hpp"
#include "vm.hpp"
#include "compiler.hpp"
#include <cstdio>

VM vm;

static void resetStack() {
    vm.stackTop = vm.stack;
}

void freeVM(){
    
}

void push(Value value){
    *vm.stackTop = value;
    vm.stackTop++;
}

Value pop(){
    vm.stackTop--;
    return *vm.stackTop;
}

InterpretResult interpret(const char* source){

    Chunk chunk;

    if (!compile(source, &chunk)){
        chunk.free();
        return INTERPRET_COMPILE_ERROR;
    }

    vm.chunk = &chunk;
    vm.ip = vm.chunk -> code;

    InterpretResult result = run();

    chunk.free();

    return result;
}

InterpretResult run(){
    #define READ_BYTE() (*vm.ip++)
    #define READ_CONSTANT() (vm.chunk -> constants.values[READ_BYTE()])
    #define READ_CONSTANT_LONG() (vm.chunk -> constants.values[(uint16_t) READ_BYTE() << 8 | READ_BYTE()])
    #define READ_CONSTANT_LONG_LONG() (vm.chunk -> constants.values[(uint32_t) READ_BYTE() << 24 | \
            (uint32_t) READ_BYTE() << 16 | (uint32_t) READ_BYTE() << 8 | READ_BYTE()])

    #define BINARY_OP(op) \
        do { \
            double b = pop(); \
            double a = pop(); \
            push(a op b); \
        } while (false)

    for (;;) {

        /* 
        #ifdef DEBUG_TRACE_EXECUTION
            printf("         ");
            for (Value* slot = vm.stack; slot < vm.stackTop; slot++) {
                printf("[ ");
                printValue(*slot);
                printf(" ]");
            }
            printf("\n");
            disassembleInstruction(vm.chunk, (int)(vm.ip - vm.chunk->code));
        #endif
        */

        uint8_t instruction;
        switch (instruction = READ_BYTE()) {
            case OP_CONSTANT_LONG_LONG: {
                Value constant = READ_CONSTANT_LONG_LONG();
                push(constant);
                break;
            }
            case OP_CONSTANT_LONG: {
                Value constant = READ_CONSTANT_LONG();
                push(constant);
                break;
            }
            case OP_CONSTANT: {
                Value constant = READ_CONSTANT();
                push(constant);
                break;
            }

            case OP_ADD:      BINARY_OP(+); break;
            case OP_SUBTRACT: BINARY_OP(-); break;
            case OP_MULTIPLY: BINARY_OP(*); break;
            case OP_DIVIDE:   BINARY_OP(/); break;

            // equivalent to push(-pop()) but without incrementing and decrementing stackTop unnecessarily
            case OP_NEGATE: *(vm.stackTop - 1) = -*(vm.stackTop - 1); break;
            case OP_RETURN: {
                printValue(pop());
                printf("\n");
                return INTERPRET_OK;
            }
        }
    }

    #undef READ_BYTE
    #undef READ_CONSTANT
    #undef READ_CONSTANT_LONG
    #undef READ_CONSTANT_LONG_LONG

    return INTERPRET_OK;
}
