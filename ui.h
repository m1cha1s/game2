//
// Created by Michał Sulej on 22/10/2025.
//

#ifndef GAME2_UI_H
#define GAME2_UI_H

#include "renderer.h"
#include "platform.h"

#define UI_HASHTABLE_SIZE 1024

typedef enum {
    UIDimNone,
    UIDimPixels,
    UIDimTextContent,
    UIDimChildrenSum,
    UIDimGrow,
    UIDimSameAsWidth,
} UIDimKind;

typedef enum {
    UIDimAxisX,
    UIDimAxisY,
    UIDimAxisCount,
}UIDimAxis;

typedef struct {
    UIDimKind kind;
    f32 size;
    f32 minSize;
} UIDim;

enum {
    UIFlagsLayoutH = (1llu<<0),
    UIFlagsLayoutUV = (1llu<<1),
    UIFlagsScrollable = (1llu<<2),
    UIFlagsAlignCenter = (1llu<<3),

    UIFlagsDrawBackground = (1llu<<4),
    UIFlagsDrawBorder = (1llu<<5),
    UIFlagsDrawTextured = (1llu<<6),
    UIFlagsDrawGroupped = (1llu<<7),
    UIFlagsDrawText = (1llu<<8),
    UIFlagsDrawGradient = (1llu<<9),
    UIFlagsDrawCursor = (1llu<<9),
    UIFlagsDrawNoClip = (1llu<<10),
};

typedef struct {
    f32 padding[UIDimAxisCount];
    f32 childGap[UIDimAxisCount];
    f32 fontSize;
    Vector4 roundness;
    f32 outlineWidth;

    f32 checkBoxSize;
    f32 radialSize;

    Vector4 backgroundColor, outlineColor, textColor;
} UIStyle;

typedef struct UINode UINode;

typedef void (*UINodeDrawProc)(UINode *node);

struct UINode {
    UINode *next, *prev;
    UINode *parent;
    UINode *firstChild, *lastChild;
    UINode *hashNext, *hashPrev;

    usize hash;

    UIDim dims[UIDimAxisCount];

    f32 pos[UIDimAxisCount];
    f32 size[UIDimAxisCount];

    String text;
    usize lastFrame;

    u32 flags;

    b32 active;
    Vector2 draggingOffset;
    Vector2 value;

    UIStyle style;
    Vector4 cornerColors[4];

    u8 *editableString;
    usize cursor;

    f32 glowStrength;
};

typedef struct UINodeHashEntry {
    UINode *first;
    UINode *last;
} UINodeHashEntry;

typedef struct {
    Arena uiArena;
    UINode *uiNodeFreeList;

    b32 inputCaptured;

    UINode *root;
    UINode *parent;

    UIStyle style;

    usize frameNum;
    UINodeHashEntry hashTable[UI_HASHTABLE_SIZE];
} UIState;

extern UIState *currentState; // TODO: Move to thread local storage

void UIInit(UIState *state, usize arenaSize);
void UIFree(UIState *state);

UINode *UICreateNode(String key);

void UISetStyle(UIStyle style);

void UIBegin(UIState *state, Vector2 pos, Vector2 dims);
void UIEnd(void);

void UIPushParent(UINode *node);
void UIPopParent(void);

#define UIText(t) UITextEx((t), (t))
void UITextEx(String key, String text);

UINode *UIContainerFit(String key, u32 flags);
UINode *UIContainerGrow(String key, u32 flags);
b32 UIButton(String key, String text);

b32 UICheckBox(String key);

void UICircle(String key);
Vector2 UI2DPicker(String key, f32 width, Vector4 colorUL, Vector4 colorUR, Vector4 colorBL, Vector4 colorBR);
String UITextField(String key);

typedef struct {
    UIState state;
    UIStyle style;

    b32 open;

    Vector2 pos;
    Vector2 dims;
} UIWindow;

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

#endif //GAME2_UI_H
