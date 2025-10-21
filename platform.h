#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdint.h>
#include <stddef.h>

typedef int8_t   s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;

typedef uint8_t   u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

typedef s32 b32;

typedef size_t usize;
typedef ptrdiff_t ssize;

typedef float f32;
typedef double f64;

typedef struct Vector2 {
    f32 x, y;
} Vector2;

Vector2 Vector2Add(Vector2 a, Vector2 b);
Vector2 Vector2Sub(Vector2 a, Vector2 b);
Vector2 Vector2Scale(Vector2 a, f32 scale);
Vector2 Vector2Div(Vector2 a, Vector2 b);
f32 Vector2Mag(Vector2 a);

typedef struct Vector4 {
    f32 x, y, z, w;
} Vector4;

Vector4 Vector4Lerp(Vector4 a, Vector4 b, f32 t);

#ifndef true
#define true 1
#endif

#ifndef false
#define false 0
#endif

#ifndef NULL
#define NULL ((void*)0)
#endif

#define Lerp(a, b, t) ((a) + (t) * ((b) - (a)))
#define Min(a,b) ((a) < (b) ? (a) : (b))
#define Max(a,b) ((a) > (b) ? (a) : (b))
#define Clamp(x, min, max) (Min((max), Max((x), (min))))
#define ArrayCount(x) (sizeof(x)/sizeof(*(x)))
#define MemorySet(p, s, v) memset((p), (v), (s))
#define MemoryCopy(from, to, size) memmove((to), (from), (size))
#define OffsetOf(s, m) (usize)(&(((s*)0)->m))
#define Align(n) __attribute__((aligned(n)))
usize CStringLength(const char *cstr);

#define ARRAY_META usize capacity; usize length;
#define Array(T) Array_##T
#define ArrayDef(T) typedef struct { ARRAY_META; T *data; } Array(T)
#define ArrayDefName(T, name) typedef struct { ARRAY_META; T *data; } Array(name)

typedef struct {
    ARRAY_META
} ArrayHeader;

void *ArrayGrowf(ArrayHeader *header, void *data, usize elemSize, usize addCount);

#define ArrayPush(arr, elem) (ArrayMaybeGrow(arr, 1), (arr).data[(arr).length++]=(elem), 0)
#define ArrayPop(arr) (--(arr).length, (arr).data[(arr).length])
#define ArraySetLength(arr, len) ((arr).length < (len) ? ArrayMaybeGrow((arr), (len)-(arr).length), (arr).length = (len), 0 : ((arr).length = (len)))
#define ArrayMaybeGrow(arr, n) ((arr).length + (n) > (arr).capacity ? (arr).data = ArrayGrowf((ArrayHeader*)&(arr), (arr).data, sizeof(*(arr).data), (n)), 0 : 0)
#define ArrayFree(arr) ((arr).data ? free((arr).data), 0 : 0)

#define Slice(T) Slice_##T
#define SliceDef(T) typedef struct { usize length; T *data; } Slice(T)
#define SliceDefName(T, name) typedef struct { usize length; T *data; } Slice(name)

SliceDef(u8);

typedef Slice(u8) String;

#define MaxGamepads 4

typedef struct GameState {
    int foo;
} GameState;

typedef struct Gamepad {
    b32 available;
    
    Vector2 leftJoystick, rightJoystick;
    f32 leftTrigger, rightTrigger;
    
    b32 up : 1;
    b32 down : 1;
    b32 left : 1;
    b32 right : 1;
    b32 start : 1;
    b32 select : 1;
    b32 l3 : 1;
    b32 r3 : 1;
    b32 h : 1;
    b32 j : 1;
    b32 k : 1;
    b32 l : 1;
    b32 leftBumper : 1;
    b32 rightBumper : 1;
} Gamepad;

typedef enum {
    MouseButtonLeft,
    MouseButtonMiddle,
    MouseButtonRight,

    MouseButtonCount,
} MouseButton;

SliceDef(Gamepad);

typedef struct FrameInfo {
    u64 currentTimeNs;
    f32 deltaTime;
    
    Gamepad gamepads[MaxGamepads];

    Vector2 resolution;
} FrameInfo;

extern void GameInit(void);
extern void GameUpdateAndRender(FrameInfo *info);

void DebugBreak(void);
void GetFramebufferSize(u32 *width, u32 *height);
b32 DidFramebufferResize(void);

Slice(Gamepad) GetGamepads(void);
Vector2 GetMousePosition(void);
b32 IsMouseButtonPressed(MouseButton button);
b32 IsMouseButtonReleased(MouseButton button);
b32 IsMouseButtonDown(MouseButton button);
b32 IsMouseButtonUp(MouseButton button);

u8 *LoadFile(const char *path, usize *size);

#endif
