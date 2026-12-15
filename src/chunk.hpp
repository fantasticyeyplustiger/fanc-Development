#ifndef fanc_chunk
#define fanc_chunk

//#include "fanc_common.hpp"
#include "value.hpp"
#include <cstdint>
#include <map>

enum OpCode : uint8_t {
    OP_CONSTANT_LONG_LONG,
    OP_CONSTANT_LONG,
    OP_CONSTANT,
    OP_NIL,
    OP_TRUE,
    OP_FALSE,
    OP_POP,
    OP_POPN,
    OP_POPN_LONG,
    OP_POPN_LONG_LONG,
    OP_SET_LOCAL,
    OP_SET_LOCAL_LONG,
    OP_GET_LOCAL,
    OP_GET_LOCAL_LONG,
    OP_SET_GLOBAL,
    OP_SET_GLOBAL_LONG,
    OP_SET_GLOBAL_LONG_LONG,
    OP_GET_GLOBAL,
    OP_GET_GLOBAL_LONG,
    OP_GET_GLOBAL_LONG_LONG,
    OP_DEFINE_GLOBAL,
    OP_DEFINE_GLOBAL_LONG,
    OP_DEFINE_GLOBAL_LONG_LONG,
    OP_EQUAL,
    OP_NOT_EQUAL,
    OP_GREATER,
    OP_GREATER_EQUAL,
    OP_LESS,
    OP_LESS_EQUAL,
    OP_INC_POST_GL, // increment
    OP_INC_PRE_GL,
    OP_DEC_POST_GL, // decrement
    OP_DEC_PRE_GL,
    OP_INC_POST_GL_LONG,
    OP_INC_PRE_GL_LONG,
    OP_DEC_POST_GL_LONG,
    OP_DEC_PRE_GL_LONG,
    OP_INC_POST_LOC, // local variants
    OP_INC_PRE_LOC,
    OP_DEC_POST_LOC,
    OP_DEC_PRE_LOC,
    OP_INC_POST_LOC_LONG,
    OP_INC_PRE_LOC_LONG,
    OP_DEC_POST_LOC_LONG,
    OP_DEC_PRE_LOC_LONG,
    OP_ADD,
    OP_SUBTRACT,
    OP_MULTIPLY,
    OP_DIVIDE,
    OP_NOT,
    OP_NEGATE,
    OP_PRINT,
    OP_JUMP,
    OP_JUMP_IF_FALSE,
    OP_JUMP_IF_TRUE,
    OP_LOOP,
    OP_RETURN
};

struct Chunk {

    uint32_t count = 0;
    uint32_t capacity = 0;
    uint8_t* code = nullptr; // array of bytes
    ValueArray constants;
    std::map<uint32_t, uint32_t> lines = {};
    
    Chunk() = default;
    Chunk(uint8_t byte, uint32_t line) {write(byte, line);}

    void write(uint8_t byte);

    void write(uint8_t byte, uint32_t line);

    uint32_t writeConstant(Value value);

    uint32_t writeConstant(Value value, uint32_t line);

    // Moves amount of elements forward by an 'offset' amount:
    // i.e. move(2, 1) turns [10, 20] to [#, 10, 20];
    //      move(1, 1) turns [10, 20] to [10, #, 20];
    // Does not support rewriting elements.
    void move(uint8_t amountToMove, uint8_t offset);

    void free();

    void reset() {count = 0; capacity = 0; code = nullptr;}

    private:
        uint32_t currentLine = 0;
};


#endif
