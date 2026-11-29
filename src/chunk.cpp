#include "chunk.hpp"
#include "memory.hpp"
#include <cstdint>
#include <stdexcept>

void Chunk::free(){
    FREE_ARRAY(uint8_t, code, capacity);
    constants.free();
    reset();
}

void Chunk::write(uint8_t byte, uint16_t size){

    // Storing line numbers with Run-Length Encoding
    // If no known line number, can't use RLE
    if (lines.empty()){
        throw std::invalid_argument("Attempted to write to a chunk that doesn't know a line number yet!");
    }

    lines[currentLine] += size;

    if (capacity < count + 1) {
        int oldCapacity = capacity;

        capacity = GROW_CAPACITY(oldCapacity);
        code = GROW_ARRAY(uint8_t, code, oldCapacity, capacity);
    }

    code[count] = byte;
    count++;
}

void Chunk::write(uint8_t byte, uint16_t line, uint16_t size){
    
    if (lines.find(line) == lines.end()){
        lines[line] = 0;
        currentLine = line;
    }

    write(byte, size);
}

int Chunk::addConstant(Value value){
    constants.write(value);
    int constant = constants.count - 1;
    write(constant, 1);
    return constant;
}

int Chunk::addConstant(Value value, uint16_t line){
    constants.write(value);
    int constant = constants.count - 1;
    write(constant, line, 1);
    return constant;
}
