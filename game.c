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

    RendererSubmitFrame();
}