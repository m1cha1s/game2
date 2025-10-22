#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

Vector2 Vector2Sub(Vector2 a, Vector2 b) {
    return (Vector2){a.x-b.x, a.y-b.y};
}

Vector2 Vector2Add(Vector2 a, Vector2 b) {
    return (Vector2){a.x+b.x, a.y+b.y};
}

Vector2 Vector2Scale(Vector2 a, f32 scale) {
    return (Vector2){a.x*scale, a.y*scale};
}

Vector2 Vector2Div(Vector2 a, Vector2 b) {
    return (Vector2){a.x/b.x, a.y/b.y};
}

Vector2 Vector2Mul(Vector2 a, Vector2 b) {
    return (Vector2){a.x*b.x, a.y*b.y};
}

f32 Vector2Dot(Vector2 a, Vector2 b) {
    return a.x*b.x + a.y*b.y;
}

f32 Vector2Mag(Vector2 a) {
    f32 lensq = Vector2Dot(a, a);
    if (lensq == 0) return 0;
    return sqrt(lensq);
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

    void *newData = MemoryReserve(elemSize*newCap);
    MemoryCommit(newData, elemSize*newCap);

    if (data) {
        MemoryCopy(data, newData, elemSize*header->capacity);
        MemoryRelease(data, elemSize*header->capacity);
    }

    header->capacity = newCap;
    return newData;
}

usize CStringLength(const char *cstr) {
    usize size = 0;
    while (*(cstr++)) ++size;
    return size;
}

Vector4 Vector4Lerp(Vector4 a, Vector4 b, f32 t) {
    return (Vector4){
        .x = Lerp(a.x, b.x, t),
        .y = Lerp(a.y, b.y, t),
        .z = Lerp(a.z, b.z, t),
        .w = Lerp(a.w, b.w, t),
    };
}

static usize RoundToWordSize(usize size) {
    usize rem = size % sizeof(usize);
    if (rem) size += sizeof(usize)-rem;
    return size;
}

static usize RoundToPageSize(usize size) {
    usize rem = size % GetPageSize();
    if (rem) size += GetPageSize() - rem;
    return size;
}

void ArenaInit(Arena *arena, usize capacity) {
    arena->memory = arena->end = MemoryReserve(capacity);
    arena->capacity = capacity;
    arena->commitedSize = 0;
}

void *ArenaAlloc(Arena *arena, usize size) {
    size = RoundToWordSize(size);

    Assert(size < arena->capacity);

    u8 *mem = (u8*)arena->memory;
    u8 *commitedEnd = mem + arena->commitedSize;
    u8 *newEnd = (u8*)arena->end+size;
    Assert((usize)newEnd % sizeof(usize) == 0);

    if (newEnd > commitedEnd) {
        Assert(newEnd-mem < arena->capacity);

        usize sizeAdded = RoundToPageSize(size);
        MemoryCommit(commitedEnd, sizeAdded);
        arena->commitedSize += sizeAdded;
    }

    void *result = arena->end;
    arena->end = (usize*)newEnd;

    return result;
}

void ArenaReset(Arena *arena) {
    arena->end = arena->memory;
}

void ArenaFree(Arena *arena) {
    MemoryRelease(arena->memory, arena->capacity);
}

Arena scratchSpace = {0};

void *PoolAllocf(Arena *arena, PoolNode **pool, usize itemSize) {
    Assert(pool);

    if (*pool) {
        void *result = *pool;
        StackPop(*pool);
        return result;
    }

    return ArenaAlloc(arena, itemSize);
}
