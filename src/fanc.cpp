#include "fanc.hpp"
#include "chunk.hpp"
#include "debug.hpp"

int main(){

    Chunk chunk{OP_RETURN};

    disassembleChunk(&chunk, "test chunk");

    chunk.freeChunk();

    return 0;
}
