#ifndef fanc_value
#define fanc_value

#include "fanc_common.hpp"
#include <stdint.h>

enum ValueType : uint8_t {
    VAL_BOOL,
    VAL_NIL,
    VAL_INTEGER,
    VAL_FLOAT,
    VAL_OBJ
};

typedef struct Obj obj;

struct Value {
    ValueType type;

    union {
        bool boolean;
        int32_t integer;
        double floating;
        Obj* obj;
    } as;

    void print();
    
    // Very type strict. For example, if this value is 0 and &other is 0.0, returns false.
    bool operator==(const Value &other) const {

        if (this -> type != other.type) return false;

        switch (type) {
            case VAL_BOOL: return this -> as.boolean == other.as.boolean;
            case VAL_INTEGER: return this -> as.integer == other.as.integer;
            case VAL_FLOAT: return this -> as.floating == other.as.floating;
            case VAL_OBJ: return this -> as.obj == other.as.obj;
            default: return false;
        }
    }

    // Very type strict. For example, if this value is 0 and &other is 0.0, returns true.
    bool operator!=(const Value &other) const {
        return !operator==(other);
    }

};

#define IS_BOOL(value)    ((value).type == VAL_BOOL)
#define IS_NIL(value)     ((value).type == VAL_NIL)
#define IS_INTEGER(value) ((value).type == VAL_INTEGER)
#define IS_FLOAT(value)   ((value).type == VAL_FLOAT)
#define IS_NUMBER(value)  ((value).type == VAL_INTEGER || (value).type == VAL_FLOAT)
#define IS_OBJ(value)     ((value).type == VAL_OBJ)

#define AS_BOOL(value)    ((value).as.boolean)
#define AS_FLOAT(value)   ((value).as.floating)
#define AS_INTEGER(value) ((value).as.integer)
#define AS_OBJ(value)     ((value).as.obj)

#define BOOL_VAL(value)   ((Value){VAL_BOOL, {.boolean = value}})
#define NIL_VAL           ((Value){VAL_NIL, {.integer = 0}})
#define INT_VAL(value)    ((Value){VAL_INTEGER, {.integer = value}})
#define FLOAT_VAL(value)  ((Value){VAL_FLOAT, {.floating = value}})
#define OBJ_VAL(value)    ((Value){VAL_OBJ, {.obj = value}})

#define OBJ_TYPE(value)   (AS_OBJ(value) -> type)

struct ValueArray {
    uint32_t capacity = 0;
    uint32_t count = 0;
    Value* values = nullptr;

    ValueArray() = default;

    void write(Value value);
    void free(); // Frees from memory.
    void reset() {capacity = 0; count = 0; values = nullptr;} // Sets all values to default.
};

bool valuesEqual(Value b, Value a);

bool valuesNotEqual(Value b, Value a);

#endif
