#ifndef fanc_chunk
#define fanc_chunk

#include "fanc_common.hpp"
#include "value.hpp"
#include <map>

typedef enum {
    OP_CONSTANT_LONG,
    OP_CONSTANT,
    OP_RETURN
} OpCode;

struct Chunk {

    uint32_t count = 0;
    uint32_t capacity = 0;
    uint8_t* code = nullptr;
    ValueArray constants;
    std::map<uint16_t, uint16_t> lines = {};
    
    Chunk() = default;
    Chunk(uint8_t byte, uint16_t line, uint16_t size = 1) {write(byte, line, size);}

    

    void write(uint8_t byte, uint16_t size = 1);

    void write(uint8_t byte, uint16_t line, uint16_t size);

    int addConstant(Value value);

    int addConstant(Value value, uint16_t line);

    void free();

    void reset() {count = 0; capacity = 0; code = nullptr;}

    private:
        uint16_t currentLine = 0;
};


#endif
