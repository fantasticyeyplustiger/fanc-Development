#ifndef fanc_chunk
#define fanc_chunk

#include "fanc_common.hpp"

typedef enum {
    OP_RETURN
} OpCode;

struct Chunk {
    uint32_t count;
    uint32_t capacity;
    uint8_t* code;

    Chunk() : count(0), capacity(0), code(nullptr) {}
    Chunk(uint8_t byte) : count(0), capacity(0), code(nullptr) {writeChunk(byte);}

    void writeChunk(uint8_t byte);

    void freeChunk();

    void reset() {count = 0; capacity = 0; code = nullptr;}
};


#endif
