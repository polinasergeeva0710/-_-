#ifndef COMPARATORS_H
#define COMPARATORS_H

typedef int (*EqualsFunc)(const void *a, const void *b);
typedef int (*CmpFunc)(const void *a, const void *b);

int intEquals(const void *a, const void *b);
int cmpInt(const void *a, const void *b);

#endif