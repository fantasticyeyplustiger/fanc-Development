#ifndef fanc_table
#define fanc_table

#include "fanc_common.hpp"
#include "memory.hpp"
#include "value.hpp"
#include <cstdint>

#define TABLE_MAX_LOAD 0.75

struct Entry {
    ObjString* key;
    Value value;
};

struct Table {

    uint32_t count;
    uint32_t capacity;
    Entry* entries;

    Table() : count(0), capacity(0), entries(nullptr) {}

    Table(uint32_t count, uint32_t capacity, Entry* entries) :
        count(count), capacity(capacity), entries(entries) {}

    void adjustCapacity(uint32_t capacity);

    bool get(ObjString* key, Value* value);

    bool set(ObjString* key, Value value);

    bool deleteEntry(ObjString* key);
    
    void reset() {count = 0; capacity = 0; entries = nullptr;}

    void free() {FREE_ARRAY(Entry, entries, capacity); reset();}

    ObjString* findString(const char* chars, uint32_t length, uint32_t hash);
};

void tableAddAll(Table* from, Table* to);

#endif
