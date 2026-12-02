#ifndef fanc_chunk
#define fanc_chunk

#include "fanc_common.hpp"
#include "value.hpp"
#include <map>

enum OpCode : uint8_t {
    OP_CONSTANT_LONG_LONG,
    OP_CONSTANT_LONG,
    OP_CONSTANT,
    OP_ADD,
    OP_SUBTRACT,
    OP_MULTIPLY,
    OP_DIVIDE,
    OP_NEGATE,
    OP_RETURN
};

struct Chunk {

    uint32_t count = 0;
    uint32_t capacity = 0;
    uint8_t* code = nullptr; // array of bytes
    ValueArray constants;
    std::map<uint16_t, uint16_t> lines = {};
    
    Chunk() = default;
    Chunk(uint8_t byte, uint16_t line) {write(byte, line);}

    void write(uint8_t byte);

    void write(uint8_t byte, uint16_t line);

    void writeConstant(Value value);

    void writeConstant(Value value, uint16_t line);

    void free();

    void reset() {count = 0; capacity = 0; code = nullptr;}

    private:
        uint16_t currentLine = 0;
};


#endif
