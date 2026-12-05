#ifndef fanc_debug
#define fanc_debug

#include "chunk.hpp"

void disassembleChunk(Chunk* chunk, const char* name);
uint32_t disassembleInstruction(Chunk* chunk, uint32_t offset);
uint32_t getLineAt(Chunk* chunk, uint32_t codeIndex);

#endif
