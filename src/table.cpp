#include "table.hpp"
#include "memory.hpp"
#include "value.hpp"
#include <cstdint>
#include <cstring>

static Entry* findEntry(Entry* entries, uint32_t capacity, ObjString* key){
    uint32_t index = key -> hash % capacity;
    Entry* tombstone = nullptr;

    for (;;){
        Entry* entry = &entries[index];
        if (entry -> key == nullptr) {
            if (IS_NIL(entry -> value)) return tombstone != nullptr ? tombstone : entry;
            else if (tombstone == nullptr) tombstone = entry;
        }
        if (entry -> key == key) {
            return entry;
        }

        index = (index + 1) % capacity;
    }
}

void Table::adjustCapacity(uint32_t capacity) {
    Entry* newEntries = ALLOCATE(Entry, capacity);
    
    for (uint32_t i = 0; i < capacity; i++) {
        newEntries[i].key = nullptr;
        newEntries[i].value = NIL_VAL;
    }

    count = 0;
    for (uint32_t i = 0; i < this -> capacity; i++) {
        Entry* entry = &entries[i];
        if (entry -> key == nullptr) continue;

        Entry* dest = findEntry(newEntries, capacity, newEntries -> key);
        dest -> key = entry -> key;
        dest -> value = entry -> value;
        count++;
    }

    FREE_ARRAY(Entry, entries, capacity);
    entries = newEntries;
    this -> capacity = capacity;
}

bool Table::get(ObjString *key, Value *value){
    if (count == 0) return false;

    Entry* entry = findEntry(entries, capacity, key);

    if (entry -> key == nullptr) return false;

    *value = entry -> value;
    return true;
}

bool Table::set(ObjString *key, Value value){

    if (count + 1 > capacity * TABLE_MAX_LOAD) {
        uint32_t newCapacity = GROW_CAPACITY(capacity);
        adjustCapacity(newCapacity);
    }

    Entry* entry = findEntry(entries, capacity, key);
    bool isNewKey = entry -> key == nullptr;
    if (isNewKey && IS_NIL(entry -> value)) count++;

    entry -> key = key;
    entry -> value = value;
    return isNewKey;
}

bool Table::deleteEntry(ObjString *key){
    if (count == 0) return false;

    Entry* entry = findEntry(entries, capacity, key);
    if (entry -> key == nullptr) return false;

    // Create tombstone in the entry to represent deleted entry
    entry -> key = nullptr;
    entry -> value = BOOL_VAL(true);
    return true;
}

ObjString* Table::findString(const char *chars, uint32_t length, uint32_t hash){
    if (count == 0) return nullptr;

    uint32_t index = hash % capacity;
    for (;;) {
        Entry* entry = &entries[index];
        if (entry -> key == nullptr) {
            if (IS_NIL(entry -> value)) return nullptr;
        }
        else if (entry -> key -> byteLength == length &&
            entry -> key -> hash == hash &&
            memcmp(entry -> key -> chars, chars, length) == 0){
                return entry -> key;
            }
        
        index = (index + 1) % capacity;
    }
}

void tableAddAll(Table *from, Table *to){
    for (uint32_t i = 0; i < from -> capacity; i++){
        Entry* entry = &from -> entries[i];
        if (entry -> key != nullptr) {
            to -> set(entry -> key, entry -> value);
        }
    }
}
