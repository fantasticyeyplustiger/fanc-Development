#include "value.hpp"
#include "memory.hpp"
#include <cstdio>

void ValueArray::write(Value value){
    if (capacity < count + 1){
        int oldCapacity = capacity;
        capacity = GROW_CAPACITY(oldCapacity);
        values = GROW_ARRAY(Value, values, oldCapacity, capacity);
    }

    values[count] = value;
    count++;
}

void ValueArray::free(){
    FREE_ARRAY(Value, values, capacity);
    reset();
}

void printValue(Value value){
    printf("%g", value);
}
