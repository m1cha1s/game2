#include "platform.h"

#include <stdio.h>
#include <stdlib.h>

Vector2 Vector2Sub(Vector2 a, Vector2 b) {
    return (Vector2){a.x-b.x, a.y-b.y};
}

Vector2 Vector2Add(Vector2 a, Vector2 b) {
    return (Vector2){a.x+b.x, a.y+b.y};
}

Vector2 Vector2Scale(Vector2 a, f32 scale) {
    return (Vector2){a.x*scale, a.y*scale};
}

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
