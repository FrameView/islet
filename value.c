#include "object.h"

void initValueArray(ValueArray* arr) {
    arr->count = 0;
    arr->capacity = 0;
    arr->values = NULL;
}

void freeValueArray(ValueArray* arr) {
    FREE_ARRAY(Value, arr->values, arr->capacity);
    initValueArray(arr);
}

void writeValueArray(ValueArray* arr, Value val) {
    if (arr->capacity < arr->count + 1) {
        int oldCapacity = arr->capacity;
        arr->capacity = GROW_CAPACITY(oldCapacity);
        arr->values = GROW_ARRAY(Value, arr->values, oldCapacity, arr->capacity);
    }

    arr->values[arr->count] = val;
    arr->count++;
}

void printValue(Value val) {
    switch (val.type) {
        case VAL_BOOL:
            printf(AS_BOOL(val) ? "true" : "false"); 
            break;
        case VAL_NULL: 
            printf("null"); 
            break;
        case VAL_NUMBER: 
            printf("%g", AS_NUMBER(val)); 
            break;
        case VAL_OBJECT: 
            printObject(val); 
            break;
    }
}

bool valuesEqual(Value a, Value b) {
    if (a.type != b.type) return false;
    switch (a.type) {
        case VAL_BOOL:    return AS_BOOL(a) == AS_BOOL(b);
        case VAL_NULL:    return true;
        case VAL_NUMBER:  return AS_NUMBER(a) == AS_NUMBER(b);
        case VAL_OBJECT:  return AS_OBJECT(a) == AS_OBJECT(b);
        default:          return false;
    }
}