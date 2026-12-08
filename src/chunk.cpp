#include "chunk.hpp"
#include "memory.hpp"
#include <cstdint>
#include <stdexcept>

void Chunk::free(){
    FREE_ARRAY(uint8_t, code, capacity);
    constants.free();
    reset();
}

void Chunk::write(uint8_t byte){

    // Storing line numbers with Run-Length Encoding
    // If no known line number, can't use RLE
    if (lines.empty()){
        printf("err: %d", byte);
        throw std::invalid_argument("Attempted to write to a chunk that doesn't know a line number yet!");
    }

    ++lines[currentLine];

    if (capacity < count + 1) {
        int oldCapacity = capacity;

        capacity = GROW_CAPACITY(oldCapacity);
        code = GROW_ARRAY(uint8_t, code, oldCapacity, capacity);
    }

    code[count] = byte;
    count++;
}

void Chunk::write(uint8_t byte, uint32_t line){

    if (lines.find(line) == lines.end()){
        lines[line] = 0;
    }

    currentLine = line;

    write(byte);
}

uint32_t Chunk::writeConstant(Value value){
    constants.write(value);
    uint32_t constant = constants.count - 1;

    // Less than unsigned 8 bit...
    if (constant < 256) [[likely]] {
        write(OP_CONSTANT);
        write(constant);
    }
    // Less than unsigned 16 bit...
    else if (constant < 65536) {
        write(OP_CONSTANT_LONG);
        uint8_t highByte = (constant >> 8) & 0xFF;
        uint8_t lowByte  =  constant & 0xFF;
        write(highByte);
        write(lowByte);
    }
    // Less than unsigned 32 bit. I don't think you'd need this many constants
    // whatever i guess lol
    else [[unlikely]] {
        write(OP_CONSTANT_LONG_LONG);

        uint8_t topByte = (constant >> 24) & 0xFF;
        uint8_t middleTopByte = (constant >> 16) & 0xFF;
        uint8_t middleBottomByte = (constant >> 8) & 0xFF;
        uint8_t bottomByte = constant & 0xFF;

        write(topByte);
        write(middleTopByte);
        write(middleBottomByte);
        write(bottomByte);
    }

    return constant;
}

uint32_t Chunk::writeConstant(Value value, uint32_t line){
    constants.write(value);
    
    uint32_t constant = constants.count - 1;

    // less than unsigned 8 bit addresses available...
    if (constant < 256) [[likely]] {
        write(OP_CONSTANT, line);
        write(constant);
    }
    // less than unsigned 16 bit addresses available...
    else if (constant < 65536) {
        write(OP_CONSTANT_LONG, line);
        uint8_t highByte = (constant >> 8) & 0xFF;
        uint8_t lowByte  =  constant & 0xFF;
        write(highByte);
        write(lowByte);
    }
    // less than unsigned 32 bit. i don't think you'd need this many but
    // whatever i guess lol
    else [[unlikely]] {
        write(OP_CONSTANT_LONG_LONG, line);

        uint8_t topByte = (constant >> 24) & 0xFF;
        uint8_t middleTopByte = (constant >> 16) & 0xFF;
        uint8_t middleBottomByte = (constant >> 8) & 0xFF;
        uint8_t bottomByte = constant & 0xFF;
        
        write(topByte);
        write(middleTopByte);
        write(middleBottomByte);
        write(bottomByte);
    }

    return constant;
}

void Chunk::move(uint8_t amountToMove, uint8_t offset) {
    for (int i = 0; i < amountToMove; i++) {
        code[count - i + offset] = code[count - i];
        printf("%d\n", code[count - i]);
    }
    count += offset;
}
