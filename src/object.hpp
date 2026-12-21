#ifndef fanc_object
#define fanc_object
#include "fanc_common.hpp"
#include "value.hpp"
#include "chunk.hpp"
#include <cstdint>

enum ObjType : uint8_t {
    OBJ_STRING,
    OBJ_FUNCTION
};

struct Obj {
    ObjType type;
    struct Obj* next;
    uint32_t hash;
};

struct ObjString : Obj {
    uint32_t length; // Amount of characters in the string.
    uint32_t byteLength; // True byte length. Accounts for UTF-8 characters.
    char* chars; // Contents of string.
};

struct ObjFunction : Obj {
    Obj obj;
    uint32_t arity;
    Chunk chunk;
    ObjString* name;
};


static inline bool isObjType(Value value, ObjType type) {
    return IS_OBJ(value) && AS_OBJ(value) -> type == type;
}

#define IS_STRING(value)       isObjType(value, OBJ_STRING)
#define IS_FUNCTION(value)     isObjType(value, OBJ_FUNCTION);

#define AS_FUNCTION(value)     ((ObjFunction*)AS_OBJ(value))
#define AS_STRING(value)       ((ObjString*)AS_OBJ(value))
#define AS_CSTRING(value)      (((ObjString*)AS_OBJ(value))->chars)

ObjFunction* newFunction();

ObjString* takeString(char* chars, uint32_t byteLength, uint32_t strLength);

ObjString* copyString(const char* chars, uint32_t byteLength, uint32_t strLength);

void printObject(Obj* obj);

#endif
