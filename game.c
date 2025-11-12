#include "platform.h"
#include "renderer.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

typedef struct {
    UIState state;
    UIStyle style;

    b32 open;

    Vector2 pos;
    Vector2 dims;
} UIWindow;

UIWindow myWindow;

f32 fps = 0;
f32 fontSize = 30;

r_key_t trainKey;
r_key_t carKey;

void GameInit(void) {
    SetGlowColor(ColorFromHex(0xffffffff));
    SetGlowDistance(20);

    myWindow = (UIWindow){
        .style = {
            .padding = {10, 10},
            .roundness = {5,5,5,5},
            .fontSize = fontSize,
            .childGap = {10, 20},
            .outlineWidth = 2,
            .backgroundColor=ColorFromHex(0x181818aa),
            .outlineColor=ColorFromHex(0x453d41FF),
            .textColor=ColorFromHex(0xFFFFFFFF),
            .radialSize = 20,
            .checkBoxSize = 30
        },
        .dims = {600, 600},
    };
    
    UIInit(&myWindow.state, MB(1));

    trainKey = r_key_from_string(S("Vehicles-obj/obj/Trains/train-v1-red.obj"));
    carKey = r_key_from_string(S("Vehicles-obj/obj/Cars/car-v1-blue.obj"));
    /* trainKey = r_key_from_string(S("ico_sphere.obj")); */
    /* trainKey = r_key_from_string(S("train-v1-red.obj")); */
    /* trainKey = r_key_from_string(S("train.obj")); */
    /* trainKey = r_key_from_string(S("suzanne.obj")); */
    /* trainKey = r_key_from_string(S("Vehicles-obj/obj/Buses/bus-big-blue.obj")); */
}

UIWindow *currentWindow = NULL;

void WindowBegin(UIWindow *window) {
    currentWindow = window;

    UIBegin(&currentWindow->state, currentWindow->pos, currentWindow->dims);
    UISetStyle(currentWindow->style);
}

void WindowEnd(void) {
    UIEnd();
}

#define WindowScope(windowptr) if ((windowptr)->open) DeferLoop(WindowBegin((windowptr)), WindowEnd())

void doui();

float angle = 0;
Vector2 pos = {0};
float speed = 5;

void GameUpdateAndRender(FrameInfo *info) {
    if (info->deltaTime) fps = (fps + 1/info->deltaTime)/2;

    double time = ((double)info->currentTimeNs)/(double)1e9;

    R_BeginFrame();

    Matrix4x4 projection = Matrix4x4Perspective(M_PI/180.f*90.f, 10000, 0.1, info->resolution.x, info->resolution.y);
    /* Matrix4x4 translation = Matrix4x4Translation(sin(time), cos(time*4.4), cos(time)+2); */
    
    SetProjectionMatrix(projection);

    Vector2 dims = info->resolution;
    /* dims.x /= 2; */
    
    if (IsKeyPressed(KeyQ)) myWindow.open = !myWindow.open;

    doui();

    if (IsKeyDown(KeyW)) pos.y -= speed*info->deltaTime;
    if (IsKeyDown(KeyS)) pos.y += speed*info->deltaTime;
    if (IsKeyDown(KeyA)) pos.x -= speed*info->deltaTime;
    if (IsKeyDown(KeyD)) pos.x += speed*info->deltaTime;

    Matrix4x4 view = Matrix4x4Translation(-pos.x, 0, -pos.y);
    SetViewMatrix(view);

    Matrix4x4 model = Matrix4x4Ident();

    if (IsMouseButtonDown(MouseButtonRight))
        angle = (GetMousePosition().x/info->resolution.x)*10;
    Matrix4x4Mulip(model, Matrix4x4RotationX(angle));
    Matrix4x4Mulip(model, Matrix4x4RotationY(time));
    Matrix4x4Mulip(model, Matrix4x4Translation(1, 0, -2));

    SetModelMatrix(model);

    r_draw_model(trainKey);

    model = Matrix4x4Ident();
    Matrix4x4Mulip(model, Matrix4x4RotationX(angle));
    Matrix4x4Mulip(model, Matrix4x4RotationY((float)time));
    Matrix4x4Mulip(model, Matrix4x4Translation(-1, 0, -2));

    SetModelMatrix(model);

    r_draw_model(carKey);


    R_EndFrame();

    ArenaReset(&scratchSpace);
}

void doui() {
    WindowScope(&myWindow) {
    
        UITextEx(S("FPS meter"), TempStringFmt("FPS: %.02f\n", fps));

        UIPushParent(UIContainerGrow(S("container"), UIFlagsLayoutH | UIFlagsAlignCenter));

        UIText(S("Movement Speed: "));
        if (UIButton(S("decSpeed"), S("-"))) speed -= 1.f;
        UITextEx(S("speedTextBox"), TempStringFmt("%.02f", speed));
        if (UIButton(S("incSpeed"), S("+"))) speed += 1.f;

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

        Vector2 value = UI2DPicker(S("picker"), 200,
                                   ColorFromHex(0xff0000ff),
                                   ColorFromHex(0x00ff00ff),
                                   ColorFromHex(0x0000ffff),
                                   ColorFromHex(0x000000ff));

        Vector4 color = Vector42DLerp(ColorFromHex(0xff0000ff),
                                      ColorFromHex(0x00ff00ff),
                                      ColorFromHex(0x0000ffff),
                                      ColorFromHex(0x000000ff), value);

        UIPushParent(UIContainerGrow(S("container3"), UIFlagsAlignCenter));

        UIPushParent(UIContainerGrow(S("container4"), UIFlagsLayoutH | UIFlagsAlignCenter));

        if (UICheckBox(S("checkbox"))) {
            UIText(S("Checkboxing"));
        }

        UIPopParent();

        UIPushParent(UIContainerGrow(S("container5"), UIFlagsLayoutH | UIFlagsAlignCenter));

        UIText(S("Tile Mask Enable:"));
        SetTileMaskEn(UICheckBox(S("tileMask")));

        UIPopParent();
        UIPopParent();
        UIPopParent();
    
        if (UIButton(S("Set glow color button"), S("Set glow color"))) {
            SetGlowColor(color);
        }
    }
}
