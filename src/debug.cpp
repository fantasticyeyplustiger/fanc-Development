#include <stdio.h>
#include "debug.hpp"
#include "chunk.hpp"

static int lineOffset = 0;
static uint16_t currentLine;
static bool sameLine = false;

void disassembleChunk(Chunk *chunk, const char *name){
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

static int constantInstruction(const char* name, Chunk* chunk, int offset){
    uint8_t constant = chunk -> code[offset + 1];
    printf("%-12s %4d '", name, constant);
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
        case OP_CONSTANT:
            return constantInstruction("OP_CONSTANT", chunk, offset);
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
