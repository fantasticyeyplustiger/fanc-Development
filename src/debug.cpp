#include <stdio.h>
#include "debug.hpp"
#include "chunk.hpp"

#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>
#endif

static int lineOffset = 0;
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

    for (int offset = 0; offset < chunk -> count;) {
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

static int constantLongLongInstruction(const char* name, Chunk* chunk, int offset) {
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
    printValue(chunk -> constants.values[constant]);
    printf("'\n");
    return offset + 5;
}

static int constantLongInstruction(const char* name, Chunk* chunk, int offset) {
    uint8_t highByte = chunk -> code[offset + 1];
    uint8_t lowByte = chunk -> code[offset + 2];
    uint16_t constant = ((uint16_t) highByte << 8) | lowByte;

    printf("%-12s [%d] = '", name, constant);
    printValue(chunk -> constants.values[constant]);
    printf("'\n");
    return offset + 3;
}

static int constantInstruction(const char* name, Chunk* chunk, int offset){
    uint8_t constant = chunk -> code[offset + 1];
    printf("%-12s [%d] = '", name, constant);
    printValue(chunk -> constants.values[constant]);
    printf("'\n");
    return offset + 2;
}

static int simpleInstruction(const char* name, int offset) {
    printf("%s\n", name);
    return offset + 1;
}

int disassembleInstruction(Chunk *chunk, int offset){

    if (!sameLine){
        printf("%04d  %4d ", offset, currentLine);
        sameLine = true;
    }
    else {
        printf("%04d     | ", offset);
    }

    uint8_t instruction = chunk -> code[offset];
    switch (instruction) {
        case OP_CONSTANT_LONG_LONG:
            return constantLongLongInstruction("OP_CONSTANT_LONG_LONG", chunk, offset);
        case OP_CONSTANT_LONG:
            return constantLongInstruction("OP_CONSTANT_LONG", chunk, offset);
        case OP_CONSTANT:
            return constantInstruction("OP_CONSTANT", chunk, offset);
        
        case OP_NIL:
            return simpleInstruction("OP_NIL", offset);
        case OP_TRUE:
            return simpleInstruction("OP_TRUE", offset);
        case OP_FALSE:
            return simpleInstruction("OP_FALSE", offset);
        
        case OP_POP:
            return simpleInstruction("OP_POP", offset);

        case OP_EQUAL:
            return simpleInstruction("OP_EQUAL", offset);
        case OP_NOT_EQUAL:
            return simpleInstruction("OP_NOT_EQUAL", offset);

        case OP_GREATER:
            return simpleInstruction("OP_GREATER", offset);
        case OP_GREATER_EQUAL:
            return simpleInstruction("OP_GREATER_EQUAL", offset);
        
        case OP_LESS:
            return simpleInstruction("OP_LESS", offset);
        case OP_LESS_EQUAL:
            return simpleInstruction("OP_LESS_EQUAL", offset);

        case OP_ADD:
            return simpleInstruction("OP_ADD", offset);
        case OP_SUBTRACT:
            return simpleInstruction("OP_SUBTRACT", offset);
        case OP_MULTIPLY:
            return simpleInstruction("OP_MULTIPLY", offset);
        case OP_DIVIDE:
            return simpleInstruction("OP_DIVIDE", offset);
        
        case OP_NOT:
            return simpleInstruction("OP_NOT", offset);
        case OP_NEGATE:
            return simpleInstruction("OP_NEGATE", offset);
        case OP_PRINT:
            return simpleInstruction("OP_PRINT", offset);
        case OP_RETURN:
            return simpleInstruction("OP_RETURN", offset);
        default:
            printf("Unknown opcode %d\n", instruction);
            return offset++;
    }
}

static void findOffset(Chunk* chunk, int &offset){
    uint8_t instruction = chunk -> code[offset];
    switch (instruction){
        case OP_CONSTANT: offset += 2; break;
        default: offset++;
    }
}

int getLineAt(Chunk *chunk, int codeIndex){
    auto iterator = chunk -> lines.begin();

    currentLine = iterator -> first; // gets key
    lineOffset = 0;

    for (int offset = 0; offset < chunk -> count;) {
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
