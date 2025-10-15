#include "platform.h"

#include <stdio.h>
#include <stdlib.h>

void *ArrayGrowf(ArrayHeader *header, void *data, usize elemSize, usize addCount) {
    usize newCap = header->capacity;
    usize newLen = header->length + addCount;

    while (newCap < newLen) {
        if (newCap == 0) {
            newCap = 8;
        } else {
            newCap = newCap*2;
        }
    }

    void *newData = realloc(data, elemSize*newCap);
    header->capacity = newCap;
    return newData;
}
