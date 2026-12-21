#include "value.hpp"
#include "vm.hpp"
#include "memory.hpp"
#include "object.hpp"
#include <cstdio>
#include <cstring>

void ValueArray::write(Value value){
    if (capacity < count + 1){
        uint32_t oldCapacity = capacity;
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

bool valuesEqual(Value b, Value a){
    if (a.type != b.type) return false;
    switch (a.type) {
        case VAL_BOOL:    return AS_BOOL(a) == AS_BOOL(b);
        case VAL_NIL:     return true;
        case VAL_INTEGER: return AS_INTEGER(a) == AS_INTEGER(b);
        case VAL_FLOAT:   return AS_FLOAT(a) == AS_FLOAT(b);
        case VAL_OBJ:     return AS_OBJ(a) == AS_OBJ(b);
        default:          return false; // Unreachable.
    }
}

bool valuesNotEqual(Value b, Value a){
    if (a.type != b.type) return true;
    switch (a.type) {
        case VAL_BOOL:    return AS_BOOL(a) != AS_BOOL(b);
        case VAL_NIL:     return false;
        case VAL_INTEGER: return AS_INTEGER(a) != AS_INTEGER(b);
        case VAL_FLOAT:   return AS_FLOAT(a) != AS_FLOAT(b);
        default:          return false; // Unreachable.
    }
}

void Value::print(){
    switch (type) {
        case VAL_BOOL: printf(as.boolean ? "true" : "false"); break;
        case VAL_NIL: printf("nil"); break;
        case VAL_FLOAT: printf("%g", as.floating); break;
        case VAL_INTEGER: printf("%d", as.integer); break;
        case VAL_OBJ: printObject(as.obj); break;
    }
}
