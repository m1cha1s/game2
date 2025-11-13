#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <stdarg.h>

Vector2 Vector2Sub(Vector2 a, Vector2 b) {
    return (Vector2){a.x-b.x, a.y-b.y};
}

Vector2 Vector2Abs(Vector2 a) {
    return (Vector2){Abs(a.x), Abs(a.y)};
}

Vector2 Vector2Sign(Vector2 a) {
    return (Vector2){Sign(a.x), Sign(a.y)};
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

Vector2 Vector2PointAt(float angle) {
    return (Vector2){cosf(angle), sinf(angle)};
}

Vector2 Vector2Norm(Vector2 a) {
    float mag = Vector2Mag(a);
    return mag != 0 ? Vector2Scale(a, 1/mag) : a;
}

Vector3 Vector3Add(Vector3 a, Vector3 b) {
    return (Vector3){a.x+b.x, a.y+b.y, a.z+b.z};
}

Vector3 Vector3Sub(Vector3 a, Vector3 b) {
    return (Vector3){a.x-b.x, a.y-b.y, a.z-b.z};
}

Vector3 Vector3Scale(Vector3 a, float scale) {
    return (Vector3){a.x*scale, a.y*scale, a.z*scale};
}

float Vector3Mag(Vector3 a) {
    float magsq = a.x*a.x+a.y*a.y+a.z*a.z;
    return magsq != 0 ? sqrtf(magsq) : 0;
}

Vector3 Vector3Norm(Vector3 a) {
    float mag = Vector3Mag(a);
    return mag != 0 ? Vector3Scale(a, 1/mag) : a;
}

void *ArrayGrowf(void *data, usize elemSize, usize addCount) {
    usize newCap = ArrayCap(data);
    usize newLen = ArrayLen(data) + addCount;

    while (newCap < newLen) {
        if (newCap == 0) {
            newCap = 8;
        } else {
            newCap = newCap*2;
        }
    }

    void *newData = MemoryReserve(elemSize*newCap + sizeof(ArrayHeader));
    MemoryCommit(newData, elemSize*newCap + sizeof(ArrayHeader));

    newData = (ArrayHeader*)newData + 1;
    ArrayHdr(newData)->length = 0;

    if (data) {
        MemoryCopy(data, newData, elemSize*ArrayCap(data));

        ArrayHdr(newData)->length = ArrayHdr(data)->length;

        MemoryRelease(ArrayHdr(data), elemSize*ArrayCap(data) + sizeof(ArrayHeader));
    }

    ArrayHdr(newData)->capacity = newCap;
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

Vector4 Vector42DLerp(Vector4 a, Vector4 b, Vector4 c, Vector4 d, Vector2 t) {
    Vector4 colorUpperMix = Vector4Lerp(a, b, Clamp(t.x, 0, 1));
    Vector4 colorBottomMix = Vector4Lerp(c, d, Clamp(t.x, 0, 1));
    return Vector4Lerp(colorUpperMix, colorBottomMix, Clamp(t.y, 0, 1));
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

usize HashString(String string) {
    usize hash = 2166136261u;
    for (int i = 0; i < string.length; i++) {
        hash ^= string.data[i];
        hash *= 16777619;
    }
    return hash;
}

String StringToArena(Arena *arena, String str) {
    u8 *data = ArenaAlloc(arena, str.length);
    MemoryCopy(str.data, data, str.length);
    return (String){.data=data,.length=str.length};
}

Vector4 ColorFromHex(u32 hex) {
    u8 a = 0xff & hex;
    hex >>= 8;
    u8 b = 0xff & hex;
    hex >>= 8;
    u8 g = 0xff & hex;
    hex >>= 8;
    u8 r = 0xff & hex;

    return (Vector4){r/255.f, g/255.f, b/255.f, a/255.f};
}

b32 IsPointInRect(Vector2 point, Vector2 pos, Vector2 dims) {
    Vector2 endPoint = Vector2Add(pos, dims);
    return point.x > pos.x && point.y > pos.y && point.x < endPoint.x && point.y < endPoint.y;
}

b32 IsPointInCircle(Vector2 point, Vector2 pos, f32 radius) {
    return Vector2Mag(Vector2Sub(point, pos)) < radius;
}

b32 RectRectCollision(Vector2 pos0, Vector2 dims0, Vector2 pos1, Vector2 dims1) {
    return pos0.x < pos1.x+dims1.x && pos0.x+dims0.x > pos1.x && pos0.y < pos1.y+dims1.y && pos0.y+dims0.y > pos1.y;
}

String TempStringFmt(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);

    usize length = vsnprintf(NULL, 0, fmt, args);
    va_end(args);

    u8 *buffer = ArenaAlloc(&scratchSpace, length+1);

    va_start(args, fmt);
    length = vsnprintf((char*)buffer, length+1, fmt, args);
    va_end(args);

    return S(buffer);
}

Matrix4x4 Matrix4x4Ident(void) {
    return (Matrix4x4){
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1,
    };
}

Matrix4x4 Matrix4x4Perspective(float fov, float zfar, float znear, float width, float height) {
    float f = 1.f/tan(fov/2);
    float a = width/height;

    return (Matrix4x4) {
        f/a, 0, 0, 0,
        0, -f, 0, 0,
        0, 0, -(zfar)/(zfar-znear), -1,
        0, 0, (zfar*znear)/(znear-zfar), 0,
    };
}

Matrix4x4 Matrix4x4Translation(float x, float y, float z) {
    return Matrix4x4TranslationV((Vector3){x,y,z});
}

Matrix4x4 Matrix4x4TranslationV(Vector3 translation) {
    return (Matrix4x4){
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        translation.x, translation.y, translation.z, 1,
    };
}

Matrix4x4 Matrix4x4RotationX(float angle) {
    return (Matrix4x4) {
        1, 0, 0, 0,
        0, cosf(angle), sinf(angle), 0,
        0, -sinf(angle), cosf(angle), 0,
        0, 0, 0, 1
    };
}

Matrix4x4 Matrix4x4RotationY(float angle) {
    return (Matrix4x4) {
        cosf(angle), 0, sinf(angle), 0,
        0, 1, 0, 0,
        -sinf(angle), 0, cosf(angle), 0,
        0, 0, 0, 1
    };
}

Matrix4x4 Matrix4x4RotationZ(float angle) {
    return (Matrix4x4) {
        cosf(angle), sinf(angle), 0, 0,
        -sinf(angle), cosf(angle), 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };
}

Matrix4x4 Matrix4x4Transpose(Matrix4x4 a) {
    Matrix4x4 res;

    for (int x = 0; x < 4; ++x) {
        for (int y = 0; y < 4; ++y) {
            res.x[x][y] = a.x[y][x];
        }
    }

    return res;
}

Matrix4x4 Matrix4x4Mul(Matrix4x4 a, Matrix4x4 b) {
    Matrix4x4 at = Matrix4x4Transpose(a);
    Matrix4x4 res = {0};

    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            for (int i = 0; i < 4; ++i) {
                res.x[col][row] += at.x[row][i] * b.x[col][i];
            }
        }
    }

    return res;
}

Matrix4x4 Matrix4x4Invert(Matrix4x4 m) {
    float det;
    Matrix4x4 adj;
    float minors[9];

    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            
            int minor_idx = 0;
            for (int r = 0; r < 4; r++) {
                if (r == i) continue; // Skip the i-th row
                for (int c = 0; c < 4; c++) {
                    if (c == j) continue; // Skip the j-th column
                    minors[minor_idx++] = m.x[r][c];
                }
            }
            
            float cofactor = minors[0] * (minors[4] * minors[8] - minors[7] * minors[5]) -
                minors[3] * (minors[1] * minors[8] - minors[7] * minors[2]) +
                minors[6] * (minors[1] * minors[5] - minors[4] * minors[2]);

            if ((i + j) % 2 != 0) {
                cofactor = -cofactor;
            }
            
            adj.x[i][j] = cofactor;
        }
    }

    det = m.x[0][0] * adj.x[0][0] + m.x[1][0] * adj.x[0][1] + m.x[2][0] * adj.x[0][2] + m.x[3][0] * adj.x[0][3];


    const float EPSILON = 1e-6; // Tolerance for floating point zero check
    if (fabsf(det) < EPSILON) {
        return Matrix4x4Ident();
    }

    float inv_det = 1.0 / det;

    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            m.x[i][j] = adj.x[i][j] * inv_det;
        }
    }

    return m;

}

void Matrix4x4Print(Matrix4x4 m) {
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            printf("%f ", m.x[i][j]);
        }
        printf("\n");
    }
}

void FiLerp(float *a, float b, float decay, float dt) {
    *a = b+((*a)-b)*exp(-decay*dt);
}

b32 is_space(u8 c) {
    return c == ' ' || c == '\n' || c == '\r' || c == '\t';
}

b32 is_number(u8 c) {
    return c >= '0' && c <= '9';
}

u64 string_to_u64(String str, usize* offset) {
    u64 res = 0;
    
    usize i = 0;
    
    while (i < str.length && is_space(str.data[i])) ++i;
    
    while (i < str.length && is_number(str.data[i])) {
        res *= 10;
        res += str.data[i] - '0';
        ++i;
    }
    
    if (offset) *offset = i;
    return res;
}

s64 string_to_s64(String str, usize* offset) {
    if (!str.length) return 0;
    
    usize i = 0;
    
    while (i < str.length && is_space(str.data[i])) ++i;
    
    b32 neg = false;
    
    if (str.data[i] == '-') {
        neg = true;
        ++i;
    }
    
    usize uoffset;
    String num_str = { .data = &str.data[i], .length = str.length - i };
    u64 unum = string_to_u64(num_str, &uoffset);
    
    i += uoffset;
    
    s64 num = (s64)unum;
    
    if (offset) *offset = i;
    return neg ? -num : num;
}

f64 string_to_f64(String str, usize* offset) {
    if (!str.length) return 0;
    usize i = 0;
    
    while (i < str.length && is_space(str.data[i])) ++i;
    
    b32 neg = false;
    
    if (str.data[i] == '-') {
        neg = true;
        ++i;
    }
    
    String before_dot_str = { .data = &str.data[i], .length = str.length - i };
    
    usize before_dot_len;
    s64 before_dot = string_to_u64(before_dot_str, &before_dot_len);
    
    i += before_dot_len;
    
    if (i >= str.length || str.data[i] != '.') {
        if (offset) *offset = i;
        return neg ? -(f64)before_dot : (f64)before_dot;
    }
    
    ++i;
    
    String after_string = { .data = &str.data[i], .length = str.length - i };
    
    usize after_dot_len;
    u64 after_dot = string_to_u64(after_string, &after_dot_len);
    
    i += after_dot_len;
    
    if (offset) *offset = i;
    
    f64 after_dot_f = (f64)after_dot;
    for (usize j = 0; j < after_dot_len; ++j) {
        after_dot_f /= 10;
    }
    
    f64 res = (f64)before_dot;
    res += after_dot_f;
    return neg ? -res : res;
}

String GetFolderFromPath(String path) {
    ptrdiff_t i;
    for (i = path.length-1; i > 0; --i) {
        if (path.data[i] == '/' || path.data[i] == '\\') {
            ++i;
            break;
        }
    }

    return (String){.data = path.data, .length = i};
}

b32 StringEq(String a, String b) {
    if (a.length != b.length) return false;

    for (size_t i = 0; i < a.length; ++i) {
        if (a.data[i] != b.data[i]) {
            return false;
        }
    }

    return true;
}

String StringParserGetLine(StringParser *parser) {
    parser->loc = parser->parsedLoc;
    while (parser->loc < parser->src.length && parser->src.data[parser->loc] != '\n') parser->loc++;
    String res = { .data = &parser->src.data[parser->parsedLoc], .length = parser->loc-parser->parsedLoc };
    while (parser->loc < parser->src.length && (parser->src.data[parser->loc] == '\n' || parser->src.data[parser->loc] == '\r')) parser->loc++;

    return res;
}

String StringParserGetWord(StringParser *parser) {
    StringParserSkipWhitespace(parser);
    while (parser->loc < parser->src.length && !IsSpace(parser->src.data[parser->loc])) parser->loc++;
    return (String){ .data = &parser->src.data[parser->parsedLoc], .length = parser->loc-parser->parsedLoc};
}

void StringParserSkipWhitespace(StringParser *parser) {
    while (parser->loc < parser->src.length && IsSpace(parser->src.data[parser->loc])) parser->loc++;
    StringParserSkip(parser);
}

void StringParserSkip(StringParser *parser) {
    parser->parsedLoc = parser->loc;
}

b32 StringParserEOF(StringParser *parser) {
    return parser->parsedLoc >= parser->src.length;
}

const char *StringToCStr(Arena *arena, String str) {
    char *cstr = ArenaAlloc(arena, str.length+1);
    memcpy(cstr, str.data, str.length);
    cstr[str.length] = '\0';
    return (const char *)cstr;
}
