#ifndef fanc_value
#define fanc_value

#include "fanc_common.hpp"

typedef double Value;

struct ValueArray {
    int capacity = 0;
    int count = 0;
    Value* values = nullptr;

    ValueArray() = default;

    void write(Value value);
    void free(); // Frees from memory.
    void reset() {capacity = 0; count = 0; values = nullptr;} // Sets all values to default.
};

void printValue(Value value);

#endif
