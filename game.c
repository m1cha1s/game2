#include "platform.h"
#include "renderer.h"

#include <math.h>
#include <stdio.h>

Vector2 pos = {0};

typedef struct Foo Foo;
struct Foo {
    Foo *next;
    int a;
};

void GameInit(void) {
    Arena test;
    Foo *fooPool = NULL;

    ArenaInit(&test, MB(1));

    Foo *foo = PoolAlloc(&test, fooPool);
    foo->a = 10;

    PoolFree(fooPool, foo);

    foo = PoolAlloc(&test, fooPool);

    ArenaFree(&test);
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

b32 TextButton(const char *text, Vector2 pos) {
    Vector2 dims = MeasureCString(text);
    float padding = 20;
    Vector2 textPos = Vector2Add(pos, Vector2Add((Vector2){0, dims.y}, (Vector2){padding, padding}));
    dims = Vector2Add(dims, (Vector2){2*padding, 2*padding});

    b32 hover = IsPointInRect(GetMousePosition(), pos, dims);
    b32 down = IsMouseButtonDown(MouseButtonLeft);
    b32 released = IsMouseButtonReleased(MouseButtonLeft);
    b32 triggered = hover && released;

    Vector4 colorNormal = ColorFromHex(0xE06B80FF);
    Vector4 rimColor = ColorFromHex(0xCD2C58FF);
    Vector4 fontColor = ColorFromHex(0x5a1320ff);// ColorFromHex(0xFFE6D4FF);

    Vector4 roundness = {10, 10, 10, 10};

    SetGlowColor(ColorFromHex(0xffffffff));
    SetGlowDistance(20);
    if (!down) GroupBegin();
    DrawRectangleEx(pos, dims, roundness, colorNormal, 0);
    DrawRectangleOutlineEx(pos, dims, roundness, 2, rimColor, hover ? 1 : 0);
    if (!down) GroupEnd();
    DrawCString(textPos, 50, text, fontColor);

    return triggered;
}

void GameUpdateAndRender(FrameInfo *info) {
    Vector2 delta = Vector2Scale(info->gamepads[0].leftJoystick, 1000*info->deltaTime);
    pos = Vector2Add((Vector2){delta.x, -delta.y}, pos);

    u32 width, height;
    GetFramebufferSize(&width, &height);

    DrawRectangleEx((Vector2){0}, (Vector2){width, height}, (Vector4){0}, ColorFromHex(0xE06B80FF), 0);

    if (TextButton("Press me", (Vector2){200, 200})) {
        printf("Hello there!\n");
    }

    f64 currentTimeS = info->currentTimeNs/1e9;
    Vector4 cursorColor = {1, 1, 1, (1+sin(currentTimeS*10))*0.5};

//    DrawCircleEx(GetMousePosition(), 50, cursorColor, cursorColor, 0);

//    DrawRectangleOutlineEx(GetMousePosition(), (Vector2){200, 200}, (Vector4){10,10,10,10}, 10, cursorColor, 0);

    static Vector2 thingyPos = {850, 250};
    static b32 dragging = false;
    static Vector2 draggingOffset = {0};

    Vector2 gradPos = {800, 200};
    Vector2 dims = {400, 400};

    Vector4  colorUL = ColorFromHex(0xFF0000FF);
    Vector4  colorUR = ColorFromHex(0x00FF00FF);
    Vector4  colorBL = ColorFromHex(0x0000FFFF);
    Vector4  colorBR = ColorFromHex(0x000000FF);

    DrawRectangleGradientEx(gradPos, dims, (Vector4){0}, colorUL,
                            colorUR, colorBL, colorBR, 0);

    Vector2 uv = Vector2Div(Vector2Sub(thingyPos, gradPos), dims);

    Vector4 colorUpperMix = Vector4Lerp(colorUL, colorUR, Clamp(uv.x, 0, 1));
    Vector4 colorBottomMix = Vector4Lerp(colorBL, colorBR, Clamp(uv.x, 0, 1));
    Vector4 colorMix = Vector4Lerp(colorUpperMix, colorBottomMix, Clamp(uv.y, 0, 1));

    b32 hover = IsPointInCircle(GetMousePosition(), thingyPos, 20);

    if (hover && IsMouseButtonPressed(MouseButtonLeft)) {
        draggingOffset = Vector2Sub(thingyPos, GetMousePosition());
    }

    if ((hover || dragging) && IsMouseButtonDown(MouseButtonLeft)) {
        dragging = true;
        thingyPos = Vector2Add(GetMousePosition(), draggingOffset);
    }

    if (dragging && IsMouseButtonUp(MouseButtonLeft)) {
        dragging = false;
    }

    thingyPos.x = Clamp(thingyPos.x, gradPos.x, gradPos.x+dims.x);
    thingyPos.y = Clamp(thingyPos.y, gradPos.y, gradPos.y+dims.y);

    DrawCircleEx(thingyPos, 20, ColorFromHex(0xFFFFFFFF), ColorFromHex(0xFFFFFFFF), (hover || dragging) ? 1 : 0);
    DrawCircleEx(thingyPos, 10, colorMix, colorMix, 0);

    DrawCircleEx((Vector2){800, 500}, 50, colorMix, colorMix, 0);

    static b32 toggle = false;
    hover = IsPointInRect(GetMousePosition(), (Vector2){100, 500}, (Vector2){50, 50});
    b32 released = IsMouseButtonReleased(MouseButtonLeft);

    if (released && hover) toggle = !toggle;

    GroupBegin();
    DrawRectangleEx((Vector2){100, 500}, (Vector2){50, 50}, (Vector4){0}, ColorFromHex(0xE06B80FF), 0);

    if (toggle) {
        DrawLineEx((Vector2) {100, 500}, Vector2Add((Vector2) {100, 500}, (Vector2) {50, 50}), 2,
                   ColorFromHex(0xCD2C58FF), ColorFromHex(0xCD2C58FF), 0);
        DrawLineEx((Vector2) {100 + 50, 500}, Vector2Add((Vector2) {100, 500}, (Vector2) {0, 50}), 2,
                   ColorFromHex(0xCD2C58FF), ColorFromHex(0xCD2C58FF), 0);
    }

    DrawRectangleOutlineEx((Vector2){100, 500}, (Vector2){50, 50}, (Vector4){0}, 2, ColorFromHex(0xCD2C58FF), hover ? 1 : 0);
    GroupEnd();

    RendererSubmitFrame();

    ArenaReset(&scratchSpace);
}