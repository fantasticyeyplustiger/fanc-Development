#include "value.hpp"
#include "vm.hpp"
#include "memory.hpp"
#include <cstdio>
#include <cstring>

#define ALLOCATE_OBJ(type, objectType) \
    (type*)allocateObject(sizeof(type), objectType)

static Obj* allocateObject(size_t size, ObjType type) {
    Obj* object = (Obj*)reallocate(nullptr, 0, size);
    object -> type = type;
    object -> next = vm.objects;
    return object;
}

static ObjString* allocateString(char* chars, uint32_t byteLength, uint32_t strLength, uint32_t hash){
    ObjString* string = ALLOCATE_OBJ(ObjString, OBJ_STRING);
    string -> length = strLength;
    string -> byteLength = byteLength;
    string -> chars = chars;
    string -> hash = hash;

    vm.strings.set(OBJ_VAL(string), NIL_VAL);
    return string;
}

// Dark magic (FNV-la algorithm)
static uint32_t hashString(const char* key, const uint32_t length) {
  uint32_t hash = 2166136261u;
  for (uint32_t i = 0; i < length; i++) {
    hash ^= (uint8_t)key[i];
    hash *= 16777619;
  }
  return hash;
}

ObjString* takeString(char* chars, uint32_t byteLength, uint32_t strLength){
    uint32_t hash = hashString(chars, byteLength);

    ObjString* interned = vm.strings.findString(chars, byteLength, hash);

    if (interned != nullptr) {
        FREE_ARRAY(char, chars, byteLength + 1);
        return interned;
    }

    return allocateString(chars, byteLength, strLength, hash);
}

ObjString* copyString(const char* chars, uint32_t byteLength, uint32_t strLength){
    uint32_t hash = hashString(chars, byteLength);

    ObjString* interned = vm.strings.findString(chars, byteLength, hash);

    if (interned != nullptr) return interned;

    char* heapChars = ALLOCATE(char, byteLength + 1);
    memcpy(heapChars, chars, byteLength);
    heapChars[byteLength] = '\0';
    return allocateString(heapChars, byteLength, strLength, hash);
}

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

bool valuesEqual(Value a, Value b){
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

bool valuesNotEqual(Value a, Value b){
    if (a.type != b.type) return true;
    switch (a.type) {
        case VAL_BOOL:    return AS_BOOL(a) != AS_BOOL(b);
        case VAL_NIL:     return false;
        case VAL_INTEGER: return AS_INTEGER(a) != AS_INTEGER(b);
        case VAL_FLOAT:   return AS_FLOAT(a) != AS_FLOAT(b);
        default:          return false; // Unreachable.
    }
}

void printObject(Value value){
    switch (OBJ_TYPE(value)) {
        case OBJ_STRING:
            printf("%s", AS_CSTRING(value));
            break;
    }
}

void printValue(Value value){
    switch (value.type) {
        case VAL_BOOL: printf(AS_BOOL(value) ? "true" : "false"); break;
        case VAL_NIL: printf("nil"); break;
        case VAL_FLOAT: printf("%g", AS_FLOAT(value)); break;
        case VAL_INTEGER: printf("%d", AS_INTEGER(value)); break;
        case VAL_OBJ: printObject(value); break;
    }
}
