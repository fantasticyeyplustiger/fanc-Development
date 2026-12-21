#include "chunk.hpp"
//#include "fanc_common.hpp"
#include "memory.hpp"
#include "value.hpp"
#include "object.hpp"
#include "debug.hpp"
#include "vm.hpp"
#include "compiler.hpp"
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <chrono>

VM vm;

static void resetStack() {
    vm.stackTop = vm.stack;
    vm.objects = nullptr;
}

static void runtimeError(const char* format, ...) {
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputs("\n", stderr);

    CallFrame* frame = &vm.frames[vm.frameCount - 1];
    size_t instruction = frame -> ip - frame -> function -> chunk.code - 1;
    uint32_t line = getLineAt(&frame -> function -> chunk, instruction);
    fprintf(stderr, "[line %d] in script\n", line);
    resetStack();
}

void freeVM(){
    vm.strings.free();
    vm.globals.free();
    freeObjects();
}

void push(Value value){
    *vm.stackTop = value;
    ++vm.stackTop;
}

Value pop(){
    --vm.stackTop;
    return *vm.stackTop;
}

inline void pop(uint32_t n){
    vm.stackTop -= n;
}

static Value safePop() {
    return *(vm.stackTop - 1);
}

static Value peek(int distance) {
    return vm.stackTop[-1 - distance];
}

static bool isFalsey(Value value) {
    switch (value.type) {
        case VAL_NIL: return true;
        case VAL_BOOL: return !AS_BOOL(value);
        case VAL_FLOAT: return AS_FLOAT(value) == 0.0;
        case VAL_INTEGER: return AS_INTEGER(value) == 0;
        default: {
            return IS_STRING(value) && AS_STRING(value) -> length == 0;
        }
    }
}

static void concatenate(){
    ObjString* b = AS_STRING(pop());
    ObjString* a = AS_STRING(pop());

    uint32_t byteLength = a -> byteLength + b -> byteLength;
    uint32_t strLength = a -> length + b -> length;

    char* chars = ALLOCATE(char, byteLength + 1);
    memcpy(chars, a -> chars, a -> length);
    memcpy(chars + a -> length, b -> chars, b -> length);
    chars[byteLength] = '\0';

    ObjString* result = takeString(chars, byteLength, strLength);
    push(OBJ_VAL(result));
}

static void concatenateNumber(){
    Value vb = pop();
    std::string b = IS_FLOAT(vb) ? std::to_string(AS_FLOAT(vb)) : std::to_string(AS_INTEGER(vb));
    ObjString* a = AS_STRING(pop());

    uint32_t byteLength = a -> byteLength + b.length();
    uint32_t strLength = a -> length + b.length(); // numbers don't have unicode so no need to worry
    char* chars = ALLOCATE(char, byteLength + 1);

    memcpy(chars, a -> chars, a -> length);
    memcpy(chars + a -> length, b.c_str(), b.length());
    chars[byteLength] = '\0';

    ObjString* result = takeString(chars, byteLength, strLength);
    push(OBJ_VAL(result));
}

// Returns true if it can't find key in vm.globals
static bool getGlobal(const Value &key){
    Value value;
    if (!vm.globals.get(key, &value)) {
        runtimeError("Undefined variable '%s'!", AS_STRING(key) -> chars);
        return true;
    }
    pop(); // Gets rid of "key" in stack
    push(value);
    return false;
}

// Returns true if it can't find key in vm.globals or key is not allowed to be set
static bool setGlobal(Value &key){
    if (vm.globals.set(key, peek(0))) {
        vm.globals.deleteEntry(key);
        runtimeError("Undefined variable '%s'!", AS_STRING(key) -> chars);
        return true;
    }
    return false;
}

static void defineGlobal(Value &key){
    vm.globals.set(key, peek(0));
    pop();
    pop(); //pop both key and value from stack
}

InterpretResult interpret(const char* source){

    #define TIME() (std::chrono::steady_clock::now())

    auto compileStart = TIME();

    ObjFunction* function = compile(source);

    auto compileEnd = TIME();

    if (function == nullptr) return INTERPRET_COMPILE_ERROR;

    push(OBJ_VAL(function));

    CallFrame* frame = &vm.frames[vm.frameCount++];
    frame -> function = function;
    frame -> ip = function -> chunk.code;
    frame -> slots = vm.stack;

    auto compileElapsed = compileEnd - compileStart;

    auto runStart = TIME();

    InterpretResult result = run();

    auto runEnd = TIME();
    auto runElapsed = runEnd - runStart;

    auto compileElapsedMs = std::chrono::duration_cast<std::chrono::microseconds>(compileElapsed).count();
    auto runElapsedMs = std::chrono::duration_cast<std::chrono::microseconds>(runElapsed).count();

    printf("Compile Time: %lld us\nRun Time: %lld us", compileElapsedMs, runElapsedMs);

    return result;

    #undef TIME
}

static void incrementValue(Value* value, bool decrementing) {
    if (decrementing) {
        if (value -> type == VAL_FLOAT)        --value -> as.floating;
        else if (value -> type == VAL_INTEGER) --value -> as.integer;
        else runtimeError("Cannot decrement a non-number variable!");
    }
    else {
        if (value -> type == VAL_FLOAT)        ++value -> as.floating;
        else if (value -> type == VAL_INTEGER) ++value -> as.integer;
        else runtimeError("Cannot increment a non-number variable!");
    }
}

InterpretResult run(){

    CallFrame* frame = &vm.frames[vm.frameCount - 1];

    #define READ_BYTE() (*frame -> ip++)
    #define READ_SHORT() (frame -> ip += 2, (uint16_t)((frame -> ip[-2] << 8) | frame -> ip[-1]))
    #define READ_CONSTANT() (frame -> function -> chunk.constants.values[READ_BYTE()])
    #define READ_CONSTANT_LONG() (frame -> function -> chunk.constants.values[(uint16_t) READ_BYTE() << 8 | READ_BYTE()])
    #define READ_CONSTANT_LONG_LONG() (frame -> function -> chunk.constants.values[(uint32_t) READ_BYTE() << 24 | \
            (uint32_t) READ_BYTE() << 16 | (uint32_t) READ_BYTE() << 8 | READ_BYTE()])

    //genuine necromancy called macros
    #define INT_OP_FLOAT(op) \
        double b =  AS_FLOAT(pop()); \
        int32_t a = AS_INTEGER(pop()); \
        push(FLOAT_VAL(a op b));
    
    #define FLOAT_OP_INT(op) \
        int32_t b = AS_INTEGER(pop()); \
        double a =  AS_FLOAT(pop()); \
        push(FLOAT_VAL(a op b));
    
    #define INT_OP_INT(op) \
        int32_t b = AS_INTEGER(pop()); \
        int32_t a = AS_INTEGER(pop()); \
        push(INT_VAL(a op b));

    #define FLOAT_OP_FLOAT(op) \
        double b = AS_FLOAT(pop()); \
        double a = AS_FLOAT(pop()); \
        push(FLOAT_VAL(a op b));
    
    #define INT_OP_FLOAT_BOOL(op) \
        double b =  AS_FLOAT(pop()); \
        int32_t a = AS_INTEGER(pop()); \
        push(BOOL_VAL(a op b));
    
    #define FLOAT_OP_INT_BOOL(op) \
        int32_t b = AS_INTEGER(pop()); \
        double a =  AS_FLOAT(pop()); \
        push(BOOL_VAL(a op b));
    
    #define INT_OP_INT_BOOL(op) \
        int32_t b = AS_INTEGER(pop()); \
        int32_t a = AS_INTEGER(pop()); \
        push(BOOL_VAL(a op b));

    #define FLOAT_OP_FLOAT_BOOL(op) \
        double b = AS_FLOAT(pop()); \
        double a = AS_FLOAT(pop()); \
        push(BOOL_VAL(a op b));

    #define BINARY_OP(op) \
        do { \
            Value vb = peek(0); \
            Value va = peek(1); \
            \
            if (!IS_NUMBER(vb) || !IS_NUMBER(va)) {\
                runtimeError("Operands must be numbers!"); \
                return INTERPRET_RUNTIME_ERROR; \
            } \
            if (IS_FLOAT(va)) { \
                if (IS_FLOAT(vb)) {FLOAT_OP_FLOAT(op);}\
                else {FLOAT_OP_INT(op);} \
            }\
            else { \
                if (IS_FLOAT(vb)) {INT_OP_FLOAT(op);} \
                else {INT_OP_INT(op);} \
            }\
            \
        } while (false)
    
    #define BINARY_OP_BOOL(op) \
        do { \
            Value vb = peek(0); \
            Value va = peek(1); \
            \
            if (!IS_NUMBER(vb) || !IS_NUMBER(va)) {\
                runtimeError("Operands must be numbers!"); \
                return INTERPRET_RUNTIME_ERROR; \
            } \
            if (IS_FLOAT(va)) { \
                if (IS_FLOAT(vb)) {FLOAT_OP_FLOAT_BOOL(op);}\
                else {FLOAT_OP_INT_BOOL(op);} \
            }\
            else { \
                if (IS_FLOAT(vb)) {INT_OP_FLOAT_BOOL(op);} \
                else {INT_OP_INT_BOOL(op);} \
            }\
            \
        } while (false)

    for (;;) {
        switch (uint8_t instruction = READ_BYTE()) {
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

            case OP_NIL:   push(NIL_VAL); break;
            case OP_TRUE:  push(BOOL_VAL(true)); break;
            case OP_FALSE: push(BOOL_VAL(false)); break;

            case OP_POP: vm.stackTop--; break;
            case OP_POPN: {
                uint8_t popAmount = READ_BYTE();
                pop(popAmount);
                break;
            }
            case OP_POPN_LONG: {
                uint16_t popAmount = uint16_t(READ_BYTE() << 8) | READ_BYTE();
                pop(popAmount);
                break;
            }
            case OP_POPN_LONG_LONG: {

                uint32_t popAmount = 
                    uint32_t(READ_BYTE() << 24) |
                    uint32_t(READ_BYTE() << 16) |
                    uint32_t(READ_BYTE() <<  8) |
                    READ_BYTE();
                
                pop(popAmount);
                break;
            }

            case OP_GET_LOCAL:{
                push(frame -> slots[uint8_t(READ_BYTE())]);
                break;
            }

            case OP_GET_LOCAL_LONG: {
                READ_SHORT();
                uint16_t slot = (uint16_t) READ_BYTE() << 8 | READ_BYTE();
                push(frame -> slots[slot]);
                break;
            }

            case OP_SET_LOCAL: frame -> slots[READ_BYTE() + 1] = peek(0); break;

            case OP_SET_LOCAL_LONG: {
                uint16_t slot = (uint16_t) READ_BYTE() << 8 | READ_BYTE();
                frame -> slots[slot + 1] = peek(0);
                break;
            }

            case OP_GET_GLOBAL: {
                if (getGlobal(READ_CONSTANT())) return INTERPRET_RUNTIME_ERROR;
                break;
            }
            case OP_GET_GLOBAL_LONG: {
                if (getGlobal(READ_CONSTANT_LONG())) return INTERPRET_RUNTIME_ERROR;
                break;
            }
            case OP_GET_GLOBAL_LONG_LONG: {
                if (getGlobal(READ_CONSTANT_LONG_LONG())) return INTERPRET_RUNTIME_ERROR;
                break;
            }

            case OP_SET_GLOBAL: {
                if (setGlobal(READ_CONSTANT())) return INTERPRET_RUNTIME_ERROR;
                break;
            }
            case OP_SET_GLOBAL_LONG: {
                if (setGlobal(READ_CONSTANT_LONG())) return INTERPRET_RUNTIME_ERROR;
                break;
            }
            case OP_SET_GLOBAL_LONG_LONG: {
                if (setGlobal(READ_CONSTANT_LONG_LONG())) return INTERPRET_RUNTIME_ERROR;
                break;
            }

            // These keys are always set as strings
            case OP_DEFINE_GLOBAL: defineGlobal(READ_CONSTANT()); break;

            case OP_DEFINE_GLOBAL_LONG: defineGlobal(READ_CONSTANT_LONG()); break;

            case OP_DEFINE_GLOBAL_LONG_LONG: defineGlobal(READ_CONSTANT_LONG_LONG()); break;

            case OP_EQUAL: {
                push(BOOL_VAL(valuesEqual(pop(), pop()))); break;
            }
            case OP_NOT_EQUAL: {
                push(BOOL_VAL(valuesNotEqual(pop(), pop()))); break;
            }
            case OP_GREATER:        BINARY_OP_BOOL(>); break;
            case OP_GREATER_EQUAL:  BINARY_OP_BOOL(>=); break;
            case OP_LESS:           BINARY_OP_BOOL(<); break;
            case OP_LESS_EQUAL:     BINARY_OP_BOOL(<=); break;

            case OP_INCREMENT: {

                uint8_t flags = READ_BYTE();

                bool decrementing = flags & INC_DECREMENT;
                bool postFix      = flags & INC_POST_FIX;
                bool isGlobal     = flags & INC_GLOBAL;
                bool isLong       = flags & INC_LONG;
                bool isLongLong   = flags & INC_LONG_LONG;

                if (isGlobal) {

                    Value globalKey;

                    if (isLong) globalKey = READ_CONSTANT_LONG();
                    else if (isLongLong) globalKey = READ_CONSTANT_LONG_LONG();
                    else globalKey = READ_CONSTANT();

                    Value value;

                    if (!vm.globals.get(globalKey, &value)) return INTERPRET_RUNTIME_ERROR;

                    if (postFix) {
                        push(value);
                        incrementValue(&value, decrementing);
                    }
                    else {
                        incrementValue(&value, decrementing);
                        push(value);
                    }
                    // no need to check for runtime error because of vm.globals.get above
                    vm.globals.set(globalKey, value);
                }

                else {
                    uint16_t localKey = (isLong) ? READ_SHORT() : uint8_t(READ_BYTE());
                    Value* value = &vm.stack[localKey]; // = local value

                    if (postFix) {
                        push(*value);
                        incrementValue(value, decrementing);
                    }
                    else {
                        incrementValue(value, decrementing);
                        push(*value);
                    }
                }
                
                break;
            }

            case OP_ADD: {

                // (va + vb)
                Value vb = peek(0);
                Value va = peek(1);

                if (IS_STRING(va)) {
                    if (IS_STRING(vb)) concatenate();
                    else if (IS_NUMBER(vb)) concatenateNumber();
                }

                else if (IS_NUMBER(va) && IS_NUMBER(vb)) {
                    // basically BINARY_OP(+) but with less type checking
                    if (IS_FLOAT(va)) {                            
                        if (IS_FLOAT(vb)) {                        
                            FLOAT_OP_FLOAT(+);                    
                        } else {                                   
                            FLOAT_OP_INT(+);                      
                        }                                          
                    } else {              
                        if (IS_FLOAT(vb)) {                        
                            INT_OP_FLOAT(+);                      
                        } else {                                   
                            INT_OP_INT(+);                        
                        }                                          
                    }         
                }
                
                else {
                    runtimeError("Operands must be a string or two numbers!");
                    return INTERPRET_RUNTIME_ERROR;
                }

                break;
            }
            case OP_SUBTRACT: BINARY_OP(-); break;
            case OP_MULTIPLY: BINARY_OP(*); break;
            case OP_DIVIDE:   BINARY_OP(/); break;

            case OP_NOT:
                *(vm.stackTop - 1) = BOOL_VAL(isFalsey(*(vm.stackTop - 1))); break;

            // equivalent to push(-pop()) but without incrementing and decrementing stackTop unnecessarily
            case OP_NEGATE: {
                if      (IS_FLOAT(*(vm.stackTop - 1)))   (*(vm.stackTop - 1)).as.floating *= -1.0;
                else if (IS_INTEGER(*(vm.stackTop - 1))) (*(vm.stackTop - 1)).as.integer *= -1;
                else{
                    runtimeError("Operand must be a number!");
                    return INTERPRET_RUNTIME_ERROR;
                }
                break;
            }
            case OP_PRINT: {
                pop().print();
                printf("\n");
                break;
            }
            case OP_JUMP: {
                frame -> ip += uint16_t(READ_SHORT());
                break;
            }
            case OP_JUMP_IF_FALSE: {
                uint16_t offset = READ_SHORT();
                if (isFalsey(peek(0))) frame -> ip += offset;
                break;
            }
            case OP_JUMP_IF_TRUE: {
                uint16_t offset = READ_SHORT();
                if (!isFalsey(peek(0))) frame -> ip += offset;
                break;
            }
            case OP_LOOP: {
                frame -> ip -= uint16_t(READ_SHORT());
                break;
            }
            case OP_RETURN: {
                printf("RETURNED\n");
                return INTERPRET_OK;
            }
        }
    }

    #undef READ_BYTE
    #undef READ_SHORT
    #undef READ_CONSTANT
    #undef READ_CONSTANT_LONG
    #undef READ_CONSTANT_LONG_LONG

    #undef BINARY_OP
    #undef BINARY_OP_BOOL
    #undef INT_OP_FLOAT_BOOL
    #undef INT_OP_FLOAT
    #undef INT_OP_INT_BOOL
    #undef INT_OP_INT
    #undef FLOAT_OP_INT_BOOL
    #undef FLOAT_OP_INT
    #undef FLOAT_OP_FLOAT_BOOL
    #undef FLOAT_OP_FLOAT

    return INTERPRET_OK;
}
