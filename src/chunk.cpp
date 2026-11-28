#include "chunk.hpp"
#include "memory.hpp"
#include <cstdint>

void Chunk::freeChunk(){
    FREE_ARRAY(uint8_t, code, capacity);
    reset();
}

void Chunk::writeChunk(uint8_t byte){
    if (capacity < count + 1) {
        int oldCapacity = capacity;

        capacity = GROW_CAPACITY(oldCapacity);
        code = GROW_ARRAY(uint8_t, code, oldCapacity, capacity);
    }

    code[count] = byte;
    count++;
}
