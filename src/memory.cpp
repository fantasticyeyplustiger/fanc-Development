#include <stdlib.h>
#include "memory.hpp"
#include "value.hpp"
#include "vm.hpp"
#include "chunk.hpp"
#include "object.hpp"

void* reallocate(void* pointer, size_t oldSize, size_t newSize) {
    if (newSize == 0) {
        free(pointer);
        return nullptr;
    }

    void* result = realloc(pointer, newSize);
    if (result == nullptr) exit(1);
    return result;
}

static void freeObject(Obj* object) {
    switch (object -> type) {
        case OBJ_STRING: {
            ObjString* string = (ObjString*) object;
            FREE_ARRAY(char, string -> chars, string -> length + 1);
            FREE(ObjString, object);
            break;
        }
        case OBJ_FUNCTION: {
            ObjFunction* function = (ObjFunction*) object;
            function -> chunk.free();
            FREE(ObjFunction, object);
            break;
        }
    }
}

void freeObjects() {
    Obj* object = vm.objects;
    while (object != nullptr) {
        Obj* next = object -> next;
        freeObject(object);
        object = next;
    }
}
