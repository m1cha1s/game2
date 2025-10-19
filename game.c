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

    RendererSubmitFrame();
}