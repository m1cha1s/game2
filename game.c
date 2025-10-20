#include "platform.h"
#include "renderer.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

Vector2 pos = {0};

void GameInit(void) {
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

b32 TextButton(const char *text, Vector2 pos) {
    Vector2 dims = MeasureCStr(text);
    float padding = 10;
    Vector2 textPos = Vector2Add(pos, Vector2Add((Vector2){0, dims.y}, (Vector2){padding, padding}));
    dims = Vector2Add(dims, (Vector2){2*padding, 2*padding});

    b32 hover = IsPointInRect(GetMousePosition(), pos, dims);
    b32 down = IsMouseButtonDown(MouseButtonLeft);
    b32 released = IsMouseButtonReleased(MouseButtonLeft);
    b32 triggered = hover && released;

    Vector4 colorNormal = ColorFromHex(0xb0ded8ff);
    Vector4 colorPressed = ColorFromHex(0x8bb1b5ff);
    Vector4 rimColor = ColorFromHex(0x004932ff);

    Vector4 roundness = {10, 10, 10, 10};

    DrawRoundedRect(pos, dims, roundness, hover ? colorPressed : colorNormal, 0);
    DrawRoundedRectLoop(pos, dims, roundness, rimColor, 2);
//    DrawCStr(textPos, 50, msg, (Vector4){165/255.f, 83/255.f, 204/255.f, 1.f});
    DrawCStr(textPos, 50, text, (Vector4){0,0,0, 1.f});

    return triggered;
}

void GameUpdateAndRender(FrameInfo *info) {
    Vector2 delta = Vector2Scale(info->gamepads[0].leftJoystick, 1000*info->deltaTime);
    pos = Vector2Add((Vector2){delta.x, -delta.y}, pos);

    DrawCircle(pos, 50, (Vector4){ 1, 0, 0, 1 });

    DrawRoundedRect((Vector2){200, 200}, (Vector2){200, 200}, (Vector4){0,0,0,0}, (Vector4){0, 1, 0, 1}, DRAW_CMD_FLAGS_USE_TEXTURE | DRAW_CMD_FLAGS_COLOR_SINGLE_COMPONENT);

    if (TextButton("Press me", (Vector2){200, 200})) {
        printf("Hello there!\n");
    }

    const char *msg = "Hello";



    RendererSubmitFrame();
}