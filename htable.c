#include "object.h"

#define TABLE_MAX_LOAD 0.75

void initHashTable(HT* ht) {
    ht->count = 0;
    ht->capacity = 0;
    ht->entries = NULL;
}

void freeHashTable(HT* ht) {
    FREE_ARRAY(Entry, ht->entries, ht->capacity);
    initHashTable(ht);
}

static Entry* findEntry(Entry* entries, int capacity, ObjString* key) {
    uint32_t index = key->hash % capacity;
    Entry* tombstone = NULL;

    for (;;) {
        Entry* entry = &entries[index];
        
        if (entry->key == NULL) {
            if (IS_NULL(entry->value)) {// Empty entry.
                return tombstone != NULL ? tombstone : entry;
            } else if (tombstone == NULL) {// We found a tombstone.
                tombstone = entry;
            }
        } else if (entry->key == key) {// We found the key.
            return entry;
        }
        index = (index + 1) % capacity;
    }
}

bool hashTableGet(HT* ht, ObjString* key, Value* val) {
    if (ht->count == 0) return false;

    Entry* entry = findEntry(ht->entries, ht->capacity, key);
    if (entry->key == NULL) return false;

    *val = entry->value;
    return true;
}

static void adjustCapacity(HT* ht, int capacity) {
    Entry* entries = ALLOCATE(Entry, capacity);
    for (int i = 0; i < capacity; i++) {
        entries[i].key = NULL;
        entries[i].value = NULL_VAL;
    }

    ht->count = 0;
    for (int i = 0; i < ht->capacity; i++) {
        Entry* entry = &ht->entries[i];
        if (entry->key == NULL) continue;

        Entry* dest = findEntry(entries, capacity, entry->key);
        dest->key = entry->key;
        dest->value = entry->value;
        ht->count++;
    }

    FREE_ARRAY(Entry, ht->entries, ht->capacity);
    ht->entries = entries;
    ht->capacity = capacity;
}

bool hashTableSet(HT* ht, ObjString* key, Value val) {
    if (ht->count + 1 > ht->capacity * TABLE_MAX_LOAD) {
        int capacity = GROW_CAPACITY(ht->capacity);
        adjustCapacity(ht, capacity);
    }

    Entry* entry = findEntry(ht->entries, ht->capacity, key);
    bool isNewKey = entry->key == NULL;
    if (isNewKey && IS_NULL(entry->value)) ht->count++;

    entry->key = key;
    entry->value = val;
    return isNewKey;
}

bool hashTableDel(HT* ht, ObjString* key) {
    if (ht->count == 0) return false;

    // Find the entry.
    Entry* entry = findEntry(ht->entries, ht->capacity, key);
    if (entry->key == NULL) return false;

    // Place a tombstone in the entry.
    entry->key = NULL;
    entry->value = BOOL_VAL(true);
    return true;
}

void hashTableCopy(HT* from, HT* to) {
    for (int i = 0; i < from->capacity; i++) {
        Entry* entry = &from->entries[i];
        if (entry->key != NULL) {
            hashTableSet(to, entry->key, entry->value);
        }
    }
}

ObjString* hashTableFindString(HT* ht, const char* chars, int length, uint32_t hash) {
    if (ht->count == 0) return NULL;

    uint32_t index = hash % ht->capacity;
    for (;;) {
        Entry* entry = &ht->entries[index];
        
        if (entry->key == NULL) {
            // Stop if we find an empty non-tombstone entry.
            if (IS_NULL(entry->value)) return NULL;

        } else if (entry->key->length == length &&
                   entry->key->hash == hash &&
                   memcmp(entry->key->chars, chars, length) == 0) {
            // We found it.
            return entry->key;
        }

        index = (index + 1) % ht->capacity;
    }
}