#ifndef fanc_value
#define fanc_value

#include "fanc_common.hpp"

enum ValueType : uint8_t {
    VAL_BOOL,
    VAL_NIL,
    VAL_NUMBER
};

typedef struct {
    ValueType type;
    union {
        bool boolean;
        double number;
    } as;
} Value;

#define IS_BOOL(value)    ((value).type == VAL_BOOL)
#define IS_NIL(value)     ((value).type == VAL_NIL)
#define IS_NUMBER(value)  ((value).type == VAL_NUMBER)

#define AS_BOOL(value)    ((value).as.boolean)
#define AS_NUMBER(value)  ((value).as.number)

#define BOOL_VAL(value)   ((Value){VAL_BOOL, {.boolean = value}})
#define NIL_VAL           ((Value){VAL_NIL, {.number = 0}})
#define NUMBER_VAL(value) ((Value){VAL_NUMBER, {.number = value}})

struct ValueArray {
    uint32_t capacity = 0;
    uint32_t count = 0;
    Value* values = nullptr;

    ValueArray() = default;

    void write(Value value);
    void free(); // Frees from memory.
    void reset() {capacity = 0; count = 0; values = nullptr;} // Sets all values to default.
};

bool valuesEqual(Value a, Value b);

bool valuesNotEqual(Value a, Value b);

void printValue(Value value);

#endif
