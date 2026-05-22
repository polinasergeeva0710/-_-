#include "comparators.h"

int intEquals(const void *a, const void *b) {
    return *(int*)a == *(int*)b;
}

int cmpInt(const void *a, const void *b) {
    return *(int*)a - *(int*)b;
}