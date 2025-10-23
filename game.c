#include "platform.h"
#include "renderer.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>

Vector2 pos = {0};

UIState state = {0};

void GameInit(void) {
    UIInit(&state, MB(1));
    SetGlowColor(ColorFromHex(0xffffffff));
    SetGlowDistance(20);
}

void GameUpdateAndRender(FrameInfo *info) {
    UIBegin(&state, (Vector2){100, 100}, (Vector2){400, 400});
    UISetStyle((UIStyle){.padding = {10, 10},
                         .roundness = {10,10,10,10},
                         .fontSize = 50,
                         .childGap = {10, 20},
                         .outlineWidth = 4,
                         .backgroundColor=ColorFromHex(0xE06B80FF),
                         .outlineColor=ColorFromHex(0xCD2C58FF),
                         .textColor=ColorFromHex(0x5a1320ff),
                         .radialSize = 20,
                         .checkBoxSize = 50});

    UIPushParent(UIContainerFit(S("container"), UIFlagsLayoutH));

    UITextEx(S("testMessage"), S("Hello"));
    UITextEx(S("testMessage2"), S("Bye"));
    UITextEx(S("testMessage3"), S("Byae"));
    UITextEx(S("testMessage4"), S("Byasde"));
    UITextEx(S("testMessage5"), S("Byasde"));

    UIPopParent();

    UICircle(S("Circle"));

//    UIPushParent(UIContainerFit(S("container2"), UIFlagsDrawBackground));

    if (UIButton(S("button"), S("Test"))) {
        printf("The auto button works:)\n");
    }

    if (UIButton(S("button2"), S("Test2"))) {
        printf("The auto button works2:)\n");
    }

    UIPushParent(UIContainerFit(S("container2"), UIFlagsLayoutH | UIFlagsAlignCenter));

    Vector2 value = UI2DPicker(S("picker"), 200, ColorFromHex(0xff0000ff), ColorFromHex(0x00ff00ff), ColorFromHex(0x0000ffff),
               ColorFromHex(0x000000ff));

    SetGlowColor(Vector42DLerp(ColorFromHex(0xff0000ff), ColorFromHex(0x00ff00ff), ColorFromHex(0x0000ffff),
                               ColorFromHex(0x000000ff), value));

    if (UICheckBox(S("checkbox"))) {
        UIText(S("Checkboxing"));
    }

    UIPopParent();

    UIEnd();

    RendererSubmitFrame();

    ArenaReset(&scratchSpace);
}