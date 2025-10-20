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

    u32 flags = DRAW_CMD_FLAGS_SHADOW;
    if (down && hover) flags |= DRAW_CMD_FLAGS_SHADOW_FLIP;
    DrawRoundedRect(pos, dims, roundness, colorNormal, flags);
    DrawRoundedRectLoop(pos, dims, roundness, rimColor, 2, DRAW_CMD_FLAGS_SHADOW);
    DrawCStr(textPos, 50, text, fontColor);

    return triggered;
}

void GameUpdateAndRender(FrameInfo *info) {
    Vector2 delta = Vector2Scale(info->gamepads[0].leftJoystick, 1000*info->deltaTime);
    pos = Vector2Add((Vector2){delta.x, -delta.y}, pos);

//    DrawRoundedRect((Vector2){200, 200}, (Vector2){200, 200}, (Vector4){0,0,0,0}, (Vector4){0, 1, 0, 1}, DRAW_CMD_FLAGS_USE_TEXTURE);

    u32 width, height;
    GetFramebufferSize(&width, &height);

    DrawRoundedRect((Vector2){0}, (Vector2){width, height}, (Vector4){0}, ColorFromHex(0xE06B80FF), 0);

    if (TextButton("Press me", (Vector2){200, 200})) {
        printf("Hello there!\n");
    }

    f64 currentTimeS = info->currentTimeNs/1e9;
    Vector4 cursorColor = {1, 1, 1, (1+sin(currentTimeS*10))*0.5};

    DrawRoundedRectLoop(GetMousePosition(), (Vector2){200, 200}, (Vector4){10,10,10,10}, cursorColor, 10, 0);

    const char *msg = "Hello";



    RendererSubmitFrame();
}