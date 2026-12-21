#include "table.hpp"
#include "memory.hpp"
#include "value.hpp"
#include "object.hpp"
#include <cstdint>
#include <cstring>

static Entry* findEntry(Entry* entries, uint32_t capacity, Value &key){
    uint32_t index = (key.type == VAL_OBJ) ? key.as.obj -> hash & (capacity - 1) : 0;

    Entry* tombstone = nullptr;

    for (;;) {
        Entry* entry = &entries[index];

        if (IS_NIL(entry -> key)) {
            if (IS_NIL(entry -> value)) return tombstone != nullptr ? tombstone : entry;
            else if (tombstone == nullptr) tombstone = entry;
        }

        if (entry -> key == key) {
            return entry;
        }

        index = (index + 1) & (capacity - 1);
    }
}

static Entry* findEntry(Entry* entries, uint32_t capacity, Obj* key){
    uint32_t index = key -> hash & (capacity - 1);
    Entry* tombstone = nullptr;

    for (;;){
        Entry* entry = &entries[index];

        if (IS_NIL(entry -> key)) {
            if (IS_NIL(entry -> value)) return tombstone != nullptr ? tombstone : entry;
            else if (tombstone == nullptr) tombstone = entry;
        }

        if (AS_OBJ(entry -> key) == key) {
            return entry;
        }

        index = (index + 1) & (capacity - 1);
    }
}

void Table::adjustCapacity(uint32_t capacity) {
    Entry* newEntries = ALLOCATE(Entry, capacity);
    
    for (uint32_t i = 0; i < capacity; i++) {
        newEntries[i].key   = NIL_VAL;
        newEntries[i].value = NIL_VAL;
    }

    count = 0;

    for (uint32_t i = 0; i < this -> capacity; i++) {
        Entry* entry = &entries[i];
        if (IS_NIL(entry -> key)) continue;

        Entry* dest = findEntry(newEntries, capacity, newEntries -> key);
        dest -> key = entry -> key;
        dest -> value = entry -> value;
        count++;
    }

    FREE_ARRAY(Entry, entries, capacity);
    entries = newEntries;
    this -> capacity = capacity;
}

bool Table::get(Value key, Value *value){
    if (count == 0) return false;

    Entry* entry = findEntry(entries, capacity, key);

    if (IS_NIL(entry -> key)) return false;

    *value = entry -> value;
    return true;
}

bool Table::set(Value key, Value value){

    if (count + 1 > capacity * TABLE_MAX_LOAD) {
        uint32_t newCapacity = GROW_CAPACITY(capacity);
        adjustCapacity(newCapacity);
    }

    Entry* entry = findEntry(entries, capacity, key);
    bool isNewKey = IS_NIL(entry -> key);

    if (isNewKey && IS_NIL(entry -> value)) count++;

    entry -> key = key;
    entry -> value = value;
    return isNewKey;
}

bool Table::deleteEntry(Value key){
    if (count == 0) return false;

    Entry* entry = findEntry(entries, capacity, key);
    if (IS_NIL(entry -> key)) return false;

    // Create tombstone in the entry to represent deleted entry
    entry -> key = NIL_VAL;
    entry -> value = BOOL_VAL(true);
    return true;
}

ObjString* Table::findString(const char *chars, uint32_t byteLength, uint32_t hash){
    if (count == 0) return nullptr;

    uint32_t index = hash & (capacity - 1);
    for (;;) {
        Entry* entry = &entries[index];
        if (IS_NIL(entry -> key)) {
            if (IS_NIL(entry -> value)) return nullptr;
        }
        else if (entry -> key.type == VAL_OBJ) {

            ObjString* str = AS_STRING(entry -> key);

            if (str -> byteLength == byteLength &&
                str -> hash == hash &&
                memcmp(str -> chars, chars, byteLength) == 0)
            
                return str;
        }
        
        index = (index + 1) & (capacity - 1);
        
    }
}

void tableAddAll(Table *from, Table *to){
    for (uint32_t i = 0; i < from -> capacity; i++){
        Entry* entry = &from -> entries[i];
        if (!IS_NIL(entry -> key)) {
            to -> set(entry -> key, entry -> value);
        }
    }
}
