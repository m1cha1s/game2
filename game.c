#include "platform.h"
#include "renderer.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

Vector2 pos = {0};

UIState state = {0};

void GameInit(void) {
    UIInit(&state, MB(1));
    SetGlowColor(ColorFromHex(0xffffffff));
    SetGlowDistance(20);
}

f32 fps = 0;
f32 fontSize = 30;

void GameUpdateAndRender(FrameInfo *info) {
    if (info->deltaTime) fps = (fps + 1/info->deltaTime)/2;

    double time = (double)info->currentTimeNs/1e9;


    Matrix4x4 projection = Matrix4x4Perspective(M_PI/180.f*90.f, 10000, 0, info->resolution.x, info->resolution.y);
    Matrix4x4 translation = Matrix4x4Translation(sin(time), cos(time*4.4), cos(time)+10);

    SetModelMatrix(translation);
    SetProjectionMatrix(projection);

    Vector2 dims = info->resolution;
    /* dims.x /= 2; */

    UIBegin(&state, (Vector2){0, 0}, dims);
    UISetStyle((UIStyle){.padding = {10, 10},
                         /* .roundness = {10,10,10,10}, */
            .roundness = {5,5,5,5},
            .fontSize = fontSize,
                         .childGap = {10, 20},
                         .outlineWidth = 2,
                         .backgroundColor=ColorFromHex(0x181818FF),
                         .outlineColor=ColorFromHex(0x453d41FF),
                         .textColor=ColorFromHex(0xFFFFFFFF),
                         .radialSize = 20,
                         .checkBoxSize = 30});

    UITextEx(S("FPS meter"), TempStringFmt("FPS: %.02f\n", fps));

    UIPushParent(UIContainerGrow(S("container"), UIFlagsLayoutH | UIFlagsAlignCenter));

    UITextEx(S("testMessage"), S("Hel\nlo"));
    UITextEx(S("testMessage2"), S("Bye"));
    UITextEx(S("testMessage3"), S("Byae"));
    UITextEx(S("testMessage4"), S("Byasde"));
    UITextEx(S("testMessage5"), S("Byasde"));

    UIPopParent();

//    UIPushParent(UIContainerFit(S("container2"), UIFlagsDrawBackground));

    if (UIButton(S("button"), S("Test"))) {
        printf("The auto button works:)\n");
    }

    if (UIButton(S("button2"), S("Test2"))) {
        printf("The auto button works2:)\n");
    }

    String tinput = UITextField(S("textInput"));

    UITextEx(S("textInputResult"), tinput);

    UIPushParent(UIContainerGrow(S("container2"), UIFlagsLayoutH | UIFlagsAlignCenter));

    Vector2 value = UI2DPicker(S("picker"), 200, ColorFromHex(0xff0000ff), ColorFromHex(0x00ff00ff), ColorFromHex(0x0000ffff),
               ColorFromHex(0x000000ff));

    Vector4 color = Vector42DLerp(ColorFromHex(0xff0000ff), ColorFromHex(0x00ff00ff), ColorFromHex(0x0000ffff),
                                  ColorFromHex(0x000000ff), value);

    if (UICheckBox(S("checkbox"))) {
        UIText(S("Checkboxing"));
    }

    // UIText(S("Tile Mask Enable:"));
    // SetTileMaskEn(UICheckBox(S("tileMask")));
    if (IsKeyPressed(KeyT)) SetTileMaskEn(true);
    if (IsKeyPressed(KeyEscape)) SetTileMaskEn(false);

    UIPopParent();

    UIEnd();

    RendererSubmitFrame();

    ArenaReset(&scratchSpace);
}
