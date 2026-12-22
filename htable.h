#ifndef islet_htable_h
#define islet_htable_h

#include "debug.h"

typedef struct {
    ObjString* key;
    Value value;
} Entry;

typedef struct {
    int count;
    int capacity;
    Entry* entries;
} HT;

void initHashTable(HT* ht);
void freeHashTable(HT* ht);
bool hashTableGet(HT* ht, ObjString* key, Value* val);
bool hashTableSet(HT* ht, ObjString* key, Value val);
bool hashTableDel(HT* ht, ObjString* key);
void hashTableCopy(HT* from, HT* to);
ObjString* hashTableFindString(HT* ht, const char* chars, int length, uint32_t hash);

#endif