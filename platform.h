#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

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

void FiLerp(float *a, float b, float decay, float dt);

typedef struct Vector2 {
    f32 x, y;
} Vector2;

Vector2 Vector2Add(Vector2 a, Vector2 b);
Vector2 Vector2Sub(Vector2 a, Vector2 b);
Vector2 Vector2Scale(Vector2 a, f32 scale);
Vector2 Vector2Div(Vector2 a, Vector2 b);
Vector2 Vector2Mul(Vector2 a, Vector2 b);
f32 Vector2Mag(Vector2 a);
Vector2 Vector2Abs(Vector2 a);
Vector2 Vector2Sign(Vector2 a);
Vector2 Vector2PointAt(float angle);
float Vector2Dot(Vector2 a, Vector2 b);
Vector2 Vector2Norm(Vector2 a);

typedef struct Vector3 {
    f32 x, y, z;
} Vector3;

Vector3 Vector3Add(Vector3 a, Vector3 b);
Vector3 Vector3Sub(Vector3 a, Vector3 b);
Vector3 Vector3Scale(Vector3 a, float scale);
Vector3 Vector3Norm(Vector3 a);

typedef struct Vector4 {
    f32 x, y, z, w;
} Vector4;

Vector4 Vector4Lerp(Vector4 a, Vector4 b, f32 t);
Vector4 Vector42DLerp(Vector4 a, Vector4 b, Vector4 c, Vector4 d, Vector2 t);

typedef struct {
    float x[4][4];
} Matrix4x4;

Matrix4x4 Matrix4x4Ident(void);
Matrix4x4 Matrix4x4Perspective(float fov, float zfar, float znear, float width, float height);
Matrix4x4 Matrix4x4Translation(float x, float y, float z);
Matrix4x4 Matrix4x4TranslationV(Vector3 translation);
Matrix4x4 Matrix4x4RotationX(float angle);
Matrix4x4 Matrix4x4RotationY(float angle);
Matrix4x4 Matrix4x4RotationZ(float angle);
Matrix4x4 Matrix4x4Transpose(Matrix4x4 a);
Matrix4x4 Matrix4x4Mul(Matrix4x4 a, Matrix4x4 b);
#define Matrix4x4Mulip(a, b) (a) = Matrix4x4Mul((b), (a))
Matrix4x4 Matrix4x4Invert(Matrix4x4 m);
void Matrix4x4Print(Matrix4x4 m);

#ifndef true
#define true 1
#endif

#ifndef false
#define false 0
#endif

#ifndef NULL
#define NULL ((void*)0)
#endif

#define KB(x) (x*1024llu)
#define MB(x) KB(x)*1024llu
#define GB(x) MB(x)*1024llu

#define SCRATCH_SPACE_SIZE MB(4)

#define IsBitSet(v, b) (((v) & (b)) == (b))
#define Assert(cond) do { if (!(cond)) { DebugBreak(); } } while(0)
#define Lerp(a, b, t) ((a) + (t) * ((b) - (a)))
#define Min(a,b) ((a) < (b) ? (a) : (b))
#define Max(a,b) ((a) > (b) ? (a) : (b))
#define Clamp(x, min, max) (Min((max), Max((x), (min))))
#define Abs(x) ((x) < 0 ? -(x) : (x))
#define Sign(x) ((x) < 0 ? -1 : 1)
#define Frac(x) ((f64)(x)-((f64)(u64)(x)))
#define Ceil(x) (Frac(x) > 0 ? (f64)((u64)(x)+1) : (x))
#define ArrayCount(x) (sizeof(x)/sizeof(*(x)))
#define MemorySet(p, s, v) memset((p), (v), (s))
#define MemoryCopy(from, to, size) memmove((to), (from), (size))
#define OffsetOf(s, m) (usize)(&(((s*)0)->m))
#define Align(n) __attribute__((aligned(n)))
#define DeferLoop(begin, end) for (int _i_ = ((begin), 0); !_i_; _i_ += 1, (end))
usize CStringLength(const char *cstr);

#define DLLPushBackNP(first, last, node, next, prev) (((first)==0?((first)=(last)=(node)):((last)->next=(node),(node)->prev=(last),(last)=(node))),(node)->next=NULL)
#define DLLRemoveNP(first, last, node, next, prev) (((first)==(last) && (first)==(node))?((first)=(last)=NULL):(((first)==(node)?((first)=(first)->next,(first)->prev=NULL):((last)==(node)?((last)=(last)->prev,(last)->next=NULL):((node)->prev->next=(node)->next)))))

#define DLLPushBack(first, last, node) DLLPushBackNP((first), (last), (node), next, prev)
#define DLLPushFront(first, last, node) DLLPushBackNP((last), (first), (node), prev, next)
#define DLLRemove(first, last, node) DLLRemoveNP((first), (last), (node), next, prev)

#define StackPushN(first, node, next) ((first)==0?((first)=(node),(node)->next=0):((node)->next=(first),(first)=(node)))
#define StackPopN(first, next) ((first)==0?(0):((first)=(first)->next))

#define StackPush(first, node) StackPushN((first), (node), next)
#define StackPop(first) StackPopN((first), next)

typedef struct {
    size_t capacity;
    size_t length;
} ArrayHeader;

void *ArrayGrowf(void *data, usize elemSize, usize addCount);

#define ArrayHdr(arr) (((ArrayHeader*)(arr))-1)
#define ArrayLen(arr) ((arr) ? ArrayHdr((arr))->length : 0)
#define ArrayCap(arr) ((arr) ? ArrayHdr((arr))->capacity : 0)
#define ArrayPush(arr, elem) (ArrayMaybeGrow(arr, 1), (arr)[ArrayHdr(arr)->length++]=(elem), 0)
#define ArrayPop(arr) (--ArrayHdr(arr)->length, (arr)[ArrayHdr(arr)->length])
#define ArrayInsert(arr, idx, v) (ArrayMaybeGrow(arr, 1), MemoryCopy((arr)+(idx), (arr)+(idx)+1, ArrayHdr(arr)->length-(idx)), ++ArrayHdr(arr)->length, (arr)[(idx)]=(v))
#define ArrayRemove(arr, idx) (MemoryCopy((arr)+(idx)+1, (arr)+(idx), ArrayHdr(arr)->length-(idx)), --ArrayHdr(arr)->length)
#define ArraySetLength(arr, len) (ArrayLen(arr) < (len) ? ArrayMaybeGrow((arr), (len)-ArrayLen(arr)), ArrayHdr(arr)->length = (len), 0 : ((arr) ? (ArrayHdr(arr)->length = (len)) : 0))
#define ArrayMaybeGrow(arr, n) (ArrayLen(arr) + (n) > ArrayCap(arr) ? (arr) = ArrayGrowf((arr), sizeof(*(arr)), (n)), 0 : 0)
#define ArrayFree(arr) ((arr) ? MemoryRelease(ArrayHdr(arr), sizeof(*(arr))*ArrayCap(arr) + sizeof(ArrayHeader)), 0 : 0)

typedef struct String {
    u8 *data;
    usize length;
} String;
#define S(s) ((String){.data=(u8*)(s), .length=CStringLength((char*)(s))})
#define SFmt(s) (int)(s).length, (const char*)(s).data

usize HashString(String string);
String TempStringFmt(const char *fmt, ...);
String GetFolderFromPath(String path);
b32 StringEq(String a, String b); 

#define IsSpace(c) is_space(c)
#define IsNumber(c) is_number(c)

b32 is_space(u8 c);
b32 is_number(u8 c);

f64 string_to_f64(String str, usize *offset);
u64 string_to_u64(String str, usize *offset);
s64 string_to_s64(String str, usize *offset);

typedef struct StringParser {
    String src;
    size_t loc;
    size_t parsedLoc;
} StringParser;

String StringParserGetLine(StringParser *parser);
String StringParserGetWord(StringParser *parser);
void StringParserSkipWhitespace(StringParser *parser);
void StringParserSkip(StringParser *parser);
b32 StringParserEOF(StringParser *parser);

typedef struct Arena {
    usize *memory;
    usize capacity;
    usize commitedSize;
    usize *end;
} Arena;

void ArenaInit(Arena *arena, usize capacity);
void *ArenaAlloc(Arena *arena, usize size);
void ArenaReset(Arena *arena);
void ArenaFree(Arena *arena);

extern Arena scratchSpace;

String StringToArena(Arena *arena, String str);
const char *StringToCStr(Arena *arena, String str);

typedef struct PoolNode PoolNode;
struct PoolNode {
    PoolNode *next;
};

void *PoolAllocf(Arena *arena, PoolNode **pool, usize itemSize);

#define PoolAlloc(arena, pool) PoolAllocf((arena), (PoolNode**)&(pool), sizeof(*(pool)))
#define PoolFree(pool, ptr) (((PoolNode*)(ptr))->next = (PoolNode*)(pool), *((void**)&(pool)) = (ptr))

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

typedef enum {
    KeyUnknown,

    KeyA,
    KeyB,
    KeyC,
    KeyD,
    KeyE,
    KeyF,
    KeyG,
    KeyH,
    KeyI,
    KeyJ,
    KeyK,
    KeyL,
    KeyM,
    KeyN,
    KeyO,
    KeyP,
    KeyQ,
    KeyR,
    KeyS,
    KeyT,
    KeyU,
    KeyV,
    KeyW,
    KeyX,
    KeyY,
    KeyZ,

    KeySpace,
    KeyEscape,
    KeyBackspace,
    KeyDelete,
    KeyEnter,
    KeyLeft,
    KeyRight,
    KeyUp,
    KeyDown,
    KeyCount,
} KeyboardKey;

typedef struct KeyEvent KeyEvent;
struct KeyEvent {
    KeyEvent *next, *prev;
    KeyboardKey key;
    u32 codepoint;
    b32 pressed;
    b32 valid;
};

typedef struct FrameInfo {
    u64 currentTimeNs;
    f32 deltaTime;
    
    Gamepad gamepads[MaxGamepads];

    Vector2 resolution;
} FrameInfo;

extern void GameInit(void);
extern void GameUpdateAndRender(FrameInfo *info);

FrameInfo *GetFrameInfo(void);

Vector4 ColorFromHex(u32 hex);
b32 IsPointInRect(Vector2 point, Vector2 pos, Vector2 dims);
b32 IsPointInCircle(Vector2 point, Vector2 pos, f32 radius);
b32 RectRectCollision(Vector2 pos0, Vector2 dims0, Vector2 pos1, Vector2 dims1);

void DebugBreak(void);

usize GetPageSize(void);
void *MemoryReserve(usize size);
void  MemoryCommit(void *ptr, usize size);
void  MemoryDecommit(void *ptr, usize size);
void  MemoryRelease(void *ptr, usize size);

void GetFramebufferSize(u32 *width, u32 *height);
b32 DidFramebufferResize(void);

KeyEvent GetKeyEvent();
b32 IsKeyPressed(KeyboardKey key);
b32 IsKeyReleased(KeyboardKey key);
b32 IsKeyUp(KeyboardKey key);
b32 IsKeyDown(KeyboardKey key);

Gamepad *GetGamepads(void);
Vector2 GetMousePosition(void);
b32 IsMouseButtonPressed(MouseButton button);
b32 IsMouseButtonReleased(MouseButton button);
b32 IsMouseButtonDown(MouseButton button);
b32 IsMouseButtonUp(MouseButton button);

u8 *LoadFile(Arena *arena, const char *path, usize *size);

#endif
