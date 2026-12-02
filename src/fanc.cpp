#include "fanc.hpp"
#include "chunk.hpp"
#include "debug.hpp"
#include "vm.hpp"

int main(){

    Chunk chunk;

    //for (int i = 0; i < 10; i++){
    //    chunk.writeConstant(i * 3, 1);
    //}
    chunk.writeConstant(1.2, 1);
    chunk.writeConstant(3.4);
    chunk.write(OP_ADD);

    chunk.writeConstant(5.6);
    chunk.write(OP_DIVIDE);
    chunk.write(OP_NEGATE);

    chunk.write(OP_RETURN);

    disassembleChunk(&chunk, "test chunk");

    interpret(&chunk);
    run();

    chunk.free();
    freeVM();

    return 0;
}
