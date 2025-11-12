#include "platform.h"
#include "renderer.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

Vector3 cameraPos = {0};
Vector3 cameraRot = {0};

Vector2 carFriction = {0};
Vector3 carPos = {0};
Vector3 carVel = {0};
Vector3 carRot = {0};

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
void update_camera(float dt);
void update_car(float dt);
void draw_car();
void draw_train();

float angle = 0;
float speed = 7;
float rotationSpeed = 3;

void GameUpdateAndRender(FrameInfo *info) {
    if (info->deltaTime) fps = (fps + 1/info->deltaTime)/2;

    double time = ((double)info->currentTimeNs)/(double)1e9;

    R_BeginFrame();

    Matrix4x4 projection = Matrix4x4Perspective(M_PI/180.f*90.f, 10000, 0.1, info->resolution.x, info->resolution.y);
    SetProjectionMatrix(projection);

    if (IsKeyPressed(KeyT)) myWindow.open = !myWindow.open;

    doui();



    Matrix4x4 model = Matrix4x4Ident();

    if (IsMouseButtonDown(MouseButtonRight))
        angle = (GetMousePosition().x/info->resolution.x)*10;

    /* carRot.y = angle; */

    update_car(info->deltaTime);
    update_camera(info->deltaTime);
    draw_car();

    draw_train();

    R_EndFrame();



    ArenaReset(&scratchSpace);
}

void update_camera(float dt) {
    float offset = 0;

    if (IsKeyDown(KeyQ)) offset = -M_PI/2;
    if (IsKeyDown(KeyE)) offset = M_PI/2;
    
    FiLerp(&cameraRot.y, carRot.y + offset, 10, dt);

    FiLerp(&cameraPos.x, carPos.x, 10, dt);
    FiLerp(&cameraPos.y, carPos.y, 10, dt);
    FiLerp(&cameraPos.z, carPos.z, 10, dt);

    Matrix4x4 view = Matrix4x4Ident();

    Matrix4x4Mulip(view, Matrix4x4Translation(-cameraPos.x, -cameraPos.y, -cameraPos.z));
    Matrix4x4Mulip(view, Matrix4x4RotationY(-cameraRot.y+M_PI/2.f));
    Matrix4x4Mulip(view, Matrix4x4Translation(0, -1, -1.5f));
    Matrix4x4Mulip(view, Matrix4x4RotationX(0.6));

    SetViewMatrix(view);

}

void update_car(float dt) {
    Vector2 heading = Vector2PointAt(-carRot.y+M_PI/2);
    
    float accel = 0;

    if (IsKeyDown(KeyW)) accel = -1;
    if (IsKeyDown(KeyS)) accel = 1;
    
    carPos.z += accel*speed*dt*heading.x;
    carPos.x += accel*speed*dt*heading.y;

    if (accel) {
        if (IsKeyDown(KeyA)) carRot.y -= rotationSpeed*dt;
        if (IsKeyDown(KeyD)) carRot.y += rotationSpeed*dt;
    }
}

void draw_car() {
    Matrix4x4 m = Matrix4x4Ident();

    Matrix4x4Mulip(m, Matrix4x4RotationX(carRot.x));
    Matrix4x4Mulip(m, Matrix4x4RotationY(carRot.y));
    Matrix4x4Mulip(m, Matrix4x4RotationZ(carRot.z));
    Matrix4x4Mulip(m, Matrix4x4Translation(carPos.x, carPos.y, carPos.z));
    SetModelMatrix(m);
    r_draw_model(carKey);
}


void draw_train() {
    Matrix4x4 m = Matrix4x4Ident();

    /* Matrix4x4Mulip(m, Matrix4x4RotationX(carRot.x)); */
    /* Matrix4x4Mulip(m, Matrix4x4RotationY(carRot.y)); */
    /* Matrix4x4Mulip(m, Matrix4x4RotationZ(carRot.z)); */
    Matrix4x4Mulip(m, Matrix4x4Translation(0, 0, 0));
    SetModelMatrix(m);
    r_draw_model(trainKey);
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

        UIPushParent(UIContainerGrow(S("container123"), UIFlagsLayoutH | UIFlagsAlignCenter));

        UIText(S("Rotation Speed: "));
        if (UIButton(S("decSpeed2"), S("-"))) rotationSpeed -= 1.f;
        UITextEx(S("rotSpeedTextBox"), TempStringFmt("%.02f", rotationSpeed));
        if (UIButton(S("incSpeed2"), S("+"))) rotationSpeed += 1.f;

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
