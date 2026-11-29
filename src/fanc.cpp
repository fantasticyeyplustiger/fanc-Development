#include "fanc.hpp"
#include "chunk.hpp"
#include "debug.hpp"
#include <cstdio>

int main(){

    Chunk chunk{OP_CONSTANT, 1, 1};

    chunk.addConstant(1.2);

    chunk.write(OP_CONSTANT, 1, 1);
    chunk.addConstant(0.3);

    chunk.write(OP_RETURN, 2, 1);
    chunk.write(OP_RETURN, 2, 1);

    disassembleChunk(&chunk, "test chunk");
    printf("Line %d", getLineAt(&chunk, 2));

    chunk.free();

    return 0;
}
