#include "fanc_common.hpp"
#include "object.hpp"
#include "memory.hpp"
#include "vm.hpp"
#include <cstring>
#include <stdio.h>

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

ObjFunction* newFunction(){
    ObjFunction* function = ALLOCATE_OBJ(ObjFunction, OBJ_FUNCTION);
    function -> arity = 0;
    function -> name = nullptr;
    new (&function -> chunk) Chunk();
    return function;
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

void printObject(Obj* obj){
    switch (obj -> type) {
        case OBJ_STRING:
            printf("%s", (((ObjString*)(obj)) -> chars)); break;
        case OBJ_FUNCTION:
            ObjFunction* function = (ObjFunction*)(obj);
            if (function -> name == nullptr) printf("<script>");
            else printf("<fn %s>", function -> name -> chars);
            break;
    }
}
