#include <stdio.h>
#include "debug.hpp"
#include "chunk.hpp"

#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>
#endif

static uint32_t lineOffset = 0;
static uint32_t currentLine;
static bool sameLine = false;

void disassembleChunk(Chunk *chunk, const char *name){

    //#if defined(_WIN32) || defined(_WIN64)
    SetConsoleOutputCP(CP_UTF8);
    //#endif

    printf("\n== %s ==\n", name);

    //for (auto i = chunk -> lines.begin(); i != chunk -> lines.end(); i++){
    //    printf("%d, %d\n", i -> first, i -> second);
    //}

    auto iterator = chunk -> lines.begin();

    currentLine = iterator -> first; // gets key

    for (uint32_t offset = 0; offset < chunk -> count;) {
        offset = disassembleInstruction(chunk, offset);

        if (offset - lineOffset >= (chunk -> lines[currentLine])) {
            lineOffset = offset;
            ++iterator;
            currentLine = iterator -> first;
            sameLine = false;
        }
    }

    printf("\n");
}

static uint32_t constantLongLongInstruction(const char* name, Chunk* chunk, uint32_t offset) {
    uint8_t topByte = chunk -> code[offset + 1];
    uint8_t middleTopByte = chunk -> code[offset + 2];
    uint8_t middleBottomByte = chunk -> code[offset + 3];
    uint8_t bottomByte = chunk -> code[offset + 4];

    // combine all bytes into a 32 bit integer
    uint32_t constant =

    ((uint32_t) topByte << 24) |
    ((uint32_t) middleTopByte << 16) |
    ((uint32_t) middleBottomByte << 8) | bottomByte;

    printf("%-12s [%d] = '", name, constant);
    chunk -> constants.values[constant].print();
    printf("'\n");
    return offset + 5;
}

static uint32_t constantLongInstruction(const char* name, Chunk* chunk, uint32_t offset) {
    uint8_t highByte = chunk -> code[offset + 1];
    uint8_t lowByte = chunk -> code[offset + 2];
    uint16_t constant = ((uint16_t) highByte << 8) | lowByte;

    printf("%-12s [%d] = '", name, constant);
    chunk -> constants.values[constant].print();
    printf("'\n");
    return offset + 3;
}

static uint32_t constantInstruction(const char* name, Chunk* chunk, uint32_t offset){
    uint8_t constant = chunk -> code[offset + 1];
    printf("%-12s [%d] = '", name, constant);
    chunk -> constants.values[constant].print();
    printf("'\n");
    return offset + 2;
}

static uint32_t byteInstruction(const char* name, Chunk* chunk, uint32_t offset) {
    uint8_t slot = chunk -> code[offset + 1];
    printf("%-16s %4d\n", name, slot);
    return offset + 2;
}

static uint32_t byteInstructionLong(const char* name, Chunk* chunk, uint32_t offset) {
    uint8_t highByte = chunk -> code[offset + 1];
    uint8_t lowByte = chunk -> code[offset + 2];
    uint16_t slot = ((uint16_t) highByte << 8) | lowByte;
    printf("%-16s %4d\n", name, slot);
    return offset + 3;
}

static uint32_t jumpInstruction(const char* name, int sign, Chunk* chunk, uint32_t offset) {
    uint16_t jump = (uint16_t)(chunk->code[offset + 1] << 8);
    jump |= chunk->code[offset + 2];
    printf("%-16s %4d -> %d\n", name, offset, offset + 3 + sign * jump);
    return offset + 3;
}

static uint32_t offset1Byte(const char* name, uint32_t offset) {
    printf("%s\n", name);
    return offset + 1;
}

uint32_t disassembleInstruction(Chunk *chunk, uint32_t offset){

    if (!sameLine){
        printf("%04d  %4d ", offset, currentLine);
        sameLine = true;
    }
    else {
        printf("%04d     | ", offset);
    }

    uint8_t instruction = chunk -> code[offset];
    switch (instruction) {
        case OP_CONSTANT:
            return constantInstruction("OP_CONSTANT", chunk, offset);
        case OP_CONSTANT_LONG:
            return constantLongInstruction("OP_CONSTANT_LONG", chunk, offset);
        case OP_CONSTANT_LONG_LONG:
            return constantLongLongInstruction("OP_CONSTANT_LONG_LONG", chunk, offset);
        
        case OP_NIL:   return offset1Byte("OP_NIL", offset);
        case OP_TRUE:  return offset1Byte("OP_TRUE", offset);
        case OP_FALSE: return offset1Byte("OP_FALSE", offset);
        case OP_POP:   return offset1Byte("OP_POP", offset);

        case OP_POPN:  return constantInstruction("OP_POPN", chunk, offset);
        case OP_POPN_LONG:  return constantLongInstruction("OP_POPN_LONG", chunk, offset);
        case OP_POPN_LONG_LONG:  return constantLongLongInstruction("OP_POPN_LONG_LONG", chunk, offset);

        case OP_GET_LOCAL: return byteInstruction("OP_GET_LOCAL", chunk, offset);
        case OP_GET_LOCAL_LONG: return byteInstructionLong("OP_GET_LOCAL_LONG", chunk, offset);

        case OP_SET_LOCAL: return byteInstruction("OP_SET_LOCAL", chunk, offset);
        case OP_SET_LOCAL_LONG: return byteInstructionLong("OP_SET_LOCAL_LONG", chunk, offset);

        case OP_GET_GLOBAL:
            return constantInstruction("OP_GET_GLOBAL", chunk, offset);
        case OP_GET_GLOBAL_LONG:
            return constantLongInstruction("OP_GET_GLOBAL_LONG", chunk, offset);
        case OP_GET_GLOBAL_LONG_LONG:
            return constantLongLongInstruction("OP_GET_GLOBAL_LONG_LONG", chunk, offset);
        
        case OP_SET_GLOBAL:
            return constantInstruction("OP_SET_GLOBAL", chunk, offset);
        case OP_SET_GLOBAL_LONG:
            return constantLongInstruction("OP_SET_GLOBAL_LONG", chunk, offset);
        case OP_SET_GLOBAL_LONG_LONG:
            return constantLongLongInstruction("OP_SET_GLOBAL_LONG_LONG", chunk, offset);

        case OP_DEFINE_GLOBAL:
            return constantInstruction("OP_DEFINE_GLOBAL", chunk, offset);
        case OP_DEFINE_GLOBAL_LONG:
            return constantLongInstruction("OP_DEFINE_GLOBAL_LONG", chunk, offset);
        case OP_DEFINE_GLOBAL_LONG_LONG:
            return constantLongLongInstruction("OP_DEFINE_GLOBAL_LONG_LONG", chunk, offset);

        case OP_EQUAL:
            return offset1Byte("OP_EQUAL", offset);
        case OP_NOT_EQUAL:
            return offset1Byte("OP_NOT_EQUAL", offset);

        case OP_GREATER:
            return offset1Byte("OP_GREATER", offset);
        case OP_GREATER_EQUAL:
            return offset1Byte("OP_GREATER_EQUAL", offset);
        
        case OP_LESS:
            return offset1Byte("OP_LESS", offset);
        case OP_LESS_EQUAL:
            return offset1Byte("OP_LESS_EQUAL", offset);

        case OP_INCREMENT: {
            offset = offset1Byte("OP_INCREMENT", offset);

            printf("Increment Flags: ");

            uint8_t flags = chunk -> code[offset];

            bool decrementing = flags & INC_DECREMENT;
            bool postFix      = flags & INC_POST_FIX;
            bool isGlobal     = flags & INC_GLOBAL;
            bool isLong       = flags & INC_LONG;
            bool isLongLong   = flags & INC_LONG_LONG;

            (decrementing) ? printf("Decrementing | ") : printf("Incrementing | ");
            (postFix) ? printf("Post-Fix Op | ") : printf("Pre-Fix Op | ");
            (isGlobal) ? printf("Global | ") : printf("Local | ");

            uint32_t index;

            if (isLongLong) {
                uint8_t topByte = chunk -> code[offset + 1];
                uint8_t middleTopByte = chunk -> code[offset + 2];
                uint8_t middleBottomByte = chunk -> code[offset + 3];
                uint8_t bottomByte = chunk -> code[offset + 4];

                // combine all bytes into a 32 bit integer
                uint32_t constant =

                ((uint32_t) topByte << 24) |
                ((uint32_t) middleTopByte << 16) |
                ((uint32_t) middleBottomByte << 8) | bottomByte;

                printf("Index: %d\n", constant);
                return offset + 4;
            }
            else if (isLong) {
                uint8_t highByte = chunk -> code[offset + 1];
                uint8_t lowByte = chunk -> code[offset + 2];
                uint16_t constant = ((uint16_t) highByte << 8) | lowByte;

                printf("Index: %d\n", constant);
                return offset + 2;
            }
            else {
                printf("Index: %d\n", uint8_t(chunk -> code[offset + 1]));
                return offset + 1;
            }
        }

        case OP_ADD:
            return offset1Byte("OP_ADD", offset);
        case OP_SUBTRACT:
            return offset1Byte("OP_SUBTRACT", offset);
        case OP_MULTIPLY:
            return offset1Byte("OP_MULTIPLY", offset);
        case OP_DIVIDE:
            return offset1Byte("OP_DIVIDE", offset);
        
        case OP_NOT:
            return offset1Byte("OP_NOT", offset);
        case OP_NEGATE:
            return offset1Byte("OP_NEGATE", offset);
        case OP_PRINT:
            return offset1Byte("OP_PRINT", offset);
        case OP_JUMP:
            return jumpInstruction("OP_JUMP", 1, chunk, offset);
        case OP_JUMP_IF_FALSE:
            return jumpInstruction("OP_JUMP_IF_FALSE", 1, chunk, offset);
        case OP_JUMP_IF_TRUE:
            return jumpInstruction("OP_JUMP_IF_TRUE", 1, chunk, offset);
        case OP_LOOP:
            return jumpInstruction("OP_LOOP", -1, chunk, offset);
        case OP_RETURN:
            return offset1Byte("OP_RETURN", offset);
        default:
            printf("Unknown opcode %d\n", instruction);
            return ++offset;
    }
}

static void findOffset(Chunk* chunk, uint32_t &offset){
    uint8_t instruction = chunk -> code[offset];
    switch (instruction){
        case OP_CONSTANT: offset += 2; break;
        default: offset++;
    }
}

uint32_t getLineAt(Chunk *chunk, uint32_t codeIndex){
    auto iterator = chunk -> lines.begin();

    currentLine = iterator -> first; // gets key
    lineOffset = 0;

    for (uint32_t offset = 0; offset < chunk -> count;) {
        findOffset(chunk, offset);

        if (offset >= codeIndex){
            return currentLine;
        }

        if (offset - lineOffset >= (iterator -> second)) {
            lineOffset = offset;
            ++iterator;
            currentLine = iterator -> first;
        }
    }

    return currentLine;
}
