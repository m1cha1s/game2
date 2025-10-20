#include "platform.h"
#include "renderer.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

Vector2 pos = {0};

void GameInit(void) {
}

void GameUpdateAndRender(FrameInfo *info) {
    Vector2 delta = Vector2Scale(info->gamepads[0].leftJoystick, 1000*info->deltaTime);
    pos = Vector2Add((Vector2){delta.x, -delta.y}, pos);

    DrawCircle(pos, 50, (Vector4){ 1, 0, 0, 1 });

    DrawRoundedRect((Vector2){200, 200}, (Vector2){200, 200}, (Vector4){0,0,0,0}, (Vector4){0, 1, 0, 1}, DRAW_CMD_FLAGS_USE_TEXTURE | DRAW_CMD_FLAGS_COLOR_SINGLE_COMPONENT);

    b32 pressed = IsMouseButtonPressed(MouseButtonLeft);
//    DrawCircle(GetMousePosition(), 50, (Vector4){ 1, pressed ? 1 : 0, 1, 1 });

    const char *msg = "Hello";

    Vector2 pos = GetMousePosition();
    Vector2 dims = MeasureCStr(msg);
    float padding = 10;
    Vector2 textPos = Vector2Add(pos, Vector2Add((Vector2){0, dims.y}, (Vector2){padding, padding}));
    dims = Vector2Add(dims, (Vector2){2*padding, 2*padding});

    DrawRoundedRect(pos, dims, (Vector4){25, 25, 25, 25}, (Vector4){83/255.f, 204/255.f, 165/255.f, 1.f}, 0);
//    DrawCStr(textPos, 50, msg, (Vector4){165/255.f, 83/255.f, 204/255.f, 1.f});
    DrawCStr(textPos, 50, msg, (Vector4){0,0,0, 1.f});

    RendererSubmitFrame();
}