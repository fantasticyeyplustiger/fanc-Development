#ifndef fanc_debug
#define fanc_debug

#include "chunk.hpp"

void disassembleChunk(Chunk* chunk, const char* name);
int disassembleInstruction(Chunk* chunk, int offset);
int getLineAt(Chunk* chunk, int codeIndex);

#endif
