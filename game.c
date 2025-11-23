#include "platform.h"
#include "renderer.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

#define TICK_RATE (1/60.f)

Vector3 cameraPos = {0};
Vector3 cameraRot = {0};

Vector2 carFriction = {10, .1};
Vector3 carPos = {0};
Vector3 carVel = {0};
Vector3 carRot = {0};

typedef struct entity_s
{
    Vector3 pos;
    Vector3 vel;
    Vector3 acc;
    
    r_key_t modelKey;
} entity_t;

entity_t *entities = NULL;

UIWindow myWindow;

f32 fps = 0;
f32 fontSize = 30;

r_key_t trainKey;
r_key_t carKey;
r_key_t trackKey;
r_key_t treeKey;

void GameInit(void) {
    SetGlowColor(ColorFromHex(0xffffffff));
    SetGlowDistance(10);
    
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
            .radialSize = 10,
            .checkBoxSize = 30
        },
        .dims = {600, 600},
    };
    
    UIInit(&myWindow.state, MB(1));
    
    trainKey = r_key_from_string(S("Vehicles-obj/obj/Trains/train-v1-red.obj"));
    carKey = r_key_from_string(S("Vehicles-obj/obj/Cars/car-v1-blue.obj"));
    trackKey = r_key_from_string(S("PathAndTerrain-obj/obj/Tracks/track-straight-double.obj"));
    treeKey = r_key_from_string(S("PathAndTerrain-obj/obj/Trees/tree-4.obj"));
    /* trainKey = r_key_from_string(S("ico_sphere.obj")); */
    /* trainKey = r_key_from_string(S("train-v1-red.obj")); */
    /* trainKey = r_key_from_string(S("train.obj")); */
    /* trainKey = r_key_from_string(S("suzanne.obj")); */
    /* trainKey = r_key_from_string(S("Vehicles-obj/obj/Buses/bus-big-blue.obj")); */
}

void doui();
void update_camera(float dt);
void update_car(float dt);
void draw_car();
void draw_track( float x, float y, float z , float roty);
void draw_tree( float x, float y, float z, float roty );
void draw_train();
void update(float dt);

float tickCounter = 0;

float angle = 0;
float speed = 7;
float rotationSpeed = 3;

void GameUpdateAndRender(FrameInfo *info) {
    if (info->deltaTime) fps = (fps + 1/info->deltaTime)/2;
    
    myWindow.dims = info->resolution;
    
    double time = ((double)info->currentTimeNs)/(double)1e9;
    
    R_BeginFrame();
    
    if (IsKeyPressed(KeyT)) myWindow.open = !myWindow.open;
    doui();
    
    tickCounter += info->deltaTime;
    while (tickCounter > TICK_RATE) {
        tickCounter -= TICK_RATE;
        update(TICK_RATE);
    }
    
    draw_car();
    draw_train();
    draw_track(0, 0, 0.6, 0);
    draw_tree(1, 0, 2, 0.2);
    
    R_EndFrame();
    
    ArenaReset(&scratchSpace);
}

void update(float dt) {
    FrameInfo *info = GetFrameInfo();
    Matrix4x4 projection = Matrix4x4Perspective(M_PI/180.f*90.f, 10000, 0.1, info->resolution.x, info->resolution.y);
    SetProjectionMatrix(projection);
    
    update_car(dt);
    update_camera(dt);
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
    
    if (accel) {
        FiLerp(&carVel.z, accel*speed*heading.x, 1, dt);
        FiLerp(&carVel.x, accel*speed*heading.y, 1, dt);
    }
    
    float sideGrip = 1;
    
    if (IsKeyDown(KeySpace)) {
        sideGrip = 0.1;
    }
    
    Vector2 carV = (Vector2){carVel.z, carVel.x};
    
    float velMag = Vector2Mag(carV);
    
    Vector2 velNorm = Vector2Norm(carV);
    float velHeadingDot = Vector2Dot(heading, velNorm);
    float velSideDot = Vector2Dot((Vector2){-heading.y, heading.x}, velNorm);
    
    float forwardFactor = velMag * velHeadingDot * carFriction.y * 1/sideGrip;
    float sideFactor = velMag * velSideDot * carFriction.x * sideGrip;
    
    carV = Vector2Add(carV, Vector2Scale(heading, -forwardFactor*dt));
    carV = Vector2Add(carV, Vector2Scale((Vector2){-heading.y, heading.x}, -sideFactor*dt));
    
    carVel.z = carV.x;
    carVel.x = carV.y;
    
    carPos.z += carVel.z*dt;
    carPos.x += carVel.x*dt;
    
    if (velMag) {
        if (IsKeyDown(KeyA)) carRot.y -= rotationSpeed*dt * Min(1/(velMag*0.5), 1);
        if (IsKeyDown(KeyD)) carRot.y += rotationSpeed*dt * Min(1/(velMag*0.5), 1);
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

void draw_track( float x, float y, float z , float roty) {
    Matrix4x4 m = Matrix4x4Ident();
    
    Matrix4x4Mulip(m, Matrix4x4RotationY(roty));
    Matrix4x4Mulip(m, Matrix4x4Translation(x, y, z));
    SetModelMatrix(m);
    r_draw_model(trackKey);
}

void draw_train() {
    Matrix4x4 m = Matrix4x4Ident();
    
    /* Matrix4x4Mulip(m, Matrix4x4RotationX(carRot.x)); */
    /* Matrix4x4Mulip(m, Matrix4x4RotationY(carRot.y)); */
    /* Matrix4x4Mulip(m, Matrix4x4RotationZ(carRot.z)); */
    Matrix4x4Mulip(m, Matrix4x4Translation(0, 0.1, 0));
    SetModelMatrix(m);
    r_draw_model(trainKey);
}

void draw_tree( float x, float y, float z, float roty ) {
    Matrix4x4 m = Matrix4x4Ident();
    
    Matrix4x4Mulip(m, Matrix4x4RotationY(roty));
    Matrix4x4Mulip(m, Matrix4x4Translation(x, y, z));
    SetModelMatrix(m);
    r_draw_model(treeKey);
}

void doui() {
    WindowScope(&myWindow) {
        
        UITextEx(S("FPS meter"), TempStringFmt("FPS: %.02f\n", fps));
        
        UIPushParent(UIContainerGrow(S("container"), UIFlagsDrawBorder | UIFlagsLayoutH | UIFlagsAlignCenter));
        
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
        
        UIPushParent(UIContainerFit(S("container3"), UIFlagsAlignCenter));
        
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
