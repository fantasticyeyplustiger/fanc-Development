#ifndef fanc_value
#define fanc_value

#include "fanc_common.hpp"

typedef double Value;

typedef struct {
    int capacity;
    int count;
    Value* values;
} ValueArray;

#endif
