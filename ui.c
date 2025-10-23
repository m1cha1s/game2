//
// Created by Michał Sulej on 22/10/2025.
//

#include "ui.h"

UIState *currentState = NULL;

void UIInit(UIState *state, usize arenaSize) {
    MemorySet(state, sizeof(*state), 0);
    ArenaInit(&state->uiArena, arenaSize);
}

void UIFree(UIState *state) {
    ArenaFree(&state->uiArena);
}

static UINode *UIGetNode(usize hash) {
    usize hashSlotIdx = hash % UI_HASHTABLE_SIZE;

    UINode *current = currentState->hashTable[hashSlotIdx].first;
    while (current) {
        if (current->hash == hash) {
            current->lastFrame = currentState->frameNum;
            current->next = current->prev = current->parent = current->firstChild = current->lastChild = NULL;
            return current;
        }
    }

    UINode *node = PoolAlloc(&currentState->uiArena, currentState->uiNodeFreeList);
    MemorySet(node, sizeof (*node), 0);

    node->hash = hash;
    node->lastFrame = currentState->frameNum;
    DLLPushBackNP(currentState->hashTable[hashSlotIdx].first, currentState->hashTable[hashSlotIdx].last, node, hashNext, hashPrev);

    node->next = node->prev = node->parent = node->firstChild = node->lastChild = NULL;

    return node;
}

UINode *UICreateNode(String key) {
    UINode *node = UIGetNode(HashString(key));
    node->parent = currentState->parent;
    node->style = currentState->style;
    node->glowStrength = 0;
    node->flags = 0;
    node->drawProc = NULL;

    DLLPushBack(currentState->parent->firstChild, currentState->parent->lastChild, node);

    return node;
}

void UIBegin(UIState *state, Vector2 pos, Vector2 dims) {
    currentState = state;

    ++currentState->frameNum;

    currentState->root = UIGetNode(HashString(S("_ROOT_")));

//    rootNode->dims[UIDimAxisX].kind = UIDimPixels;
//    rootNode->dims[UIDimAxisX].size = dims.x;
//    rootNode->dims[UIDimAxisY].kind = UIDimPixels;
//    rootNode->dims[UIDimAxisY].size = dims.y;

    currentState->root->pos[UIDimAxisX] = pos.x;
    currentState->root->pos[UIDimAxisY] = pos.y;

    currentState->root->size[UIDimAxisX] = dims.x;
    currentState->root->size[UIDimAxisY] = dims.y;

    UIPushParent(currentState->root);
}

void UIPushParent(UINode *node) {
    currentState->parent = node;
}

void UIPopParent(void) {
    if (!currentState->parent->parent) return;
    currentState->parent = currentState->parent->parent;
}

static void UISizeHorizontal(UINode *root) {
    if (!root) return;

    UINode *current = root->firstChild;

    while (current) {
        switch (current->dims[UIDimAxisX].kind) {
            case UIDimPixels: {
                current->size[UIDimAxisX] = current->dims[UIDimAxisX].size;
            } break;
            case UIDimTextContent: {
                current->size[UIDimAxisX] = MeasureString(current->text).x + 2*current->style.padding[UIDimAxisX];
            } break;
            case UIDimChildrenSum: {
                UISizeHorizontal(current);

                f32 val = 0;
                usize childCount = 0;
                UINode *child = current->firstChild;

                while (child) {
                    if ((current->flags & UIFlagsLayoutH) == UIFlagsLayoutH) {
                        ++childCount;
                        val += child->size[UIDimAxisX];
                    } else {
                        val = Max(val, child->size[UIDimAxisX]);
                    }
                    child = child->next;
                }

                current->size[UIDimAxisX] = val + 2*current->style.padding[UIDimAxisX] + (childCount ? (childCount-1)*current->style.childGap[UIDimAxisX] : 0);
            } break;
            case UIDimSameAsWidth:
            case UIDimGrow: {
                Assert(0);
            } break;
            default: break;
        }
        current = current->next;
    }
}

static void UIGrowHorizontal(UINode *root) {}

static void UISizeVertical(UINode *root) {
    if (!root) return;

    UINode *current = root->firstChild;

    while (current) {
        switch (current->dims[UIDimAxisY].kind) {
            case UIDimPixels: {
                current->size[UIDimAxisY] = current->dims[UIDimAxisY].size;
            } break;
            case UIDimTextContent: {
                current->size[UIDimAxisY] = MeasureString(current->text).y + 2*current->style.padding[UIDimAxisY];
            } break;
            case UIDimChildrenSum: {
                UISizeVertical(current);

                f32 val = 0;
                usize childCount = 0;
                UINode *child = current->firstChild;

                while (child) {
                    if ((current->flags & UIFlagsLayoutH) == UIFlagsLayoutH) {
                        val = Max(val, child->size[UIDimAxisY]);
                    } else {
                        ++childCount;
                        val += child->size[UIDimAxisY];
                    }
                    child = child->next;
                }

                current->size[UIDimAxisY] = val + 2*current->style.padding[UIDimAxisY] + (childCount ? (childCount-1)*current->style.childGap[UIDimAxisY] : 0);
            } break;
            case UIDimSameAsWidth: {
                current->size[UIDimAxisY] = current->size[UIDimAxisX];
            } break;
            case UIDimGrow: {
                Assert(0);
            } break;
            default: break;
        }
        current = current->next;
    }
}

static void UIGrowVertical(UINode *root) {}

static void UIPosition(UINode *root) {
    if (!root) return;

    UINode *current = root->firstChild;

    f32 pos[UIDimAxisCount] = {root->pos[UIDimAxisX] + root->style.padding[UIDimAxisX], root->pos[UIDimAxisY] + root->style.padding[UIDimAxisY]};
    while (current) {
        for (usize i = 0; i < UIDimAxisCount; ++i) {
            current->pos[i] = pos[i];
            b32 h = IsBitSet(root->flags, UIFlagsLayoutH);
            if ((h && (i == UIDimAxisX)) || ((!h) && (i == UIDimAxisY))) {
                pos[i] += current->size[i] + root->style.childGap[i];
            } else if (IsBitSet(root->flags, UIFlagsAlignCenter) && (root->size[i] - root->style.padding[UIDimAxisX]) > current->size[i]){
                current->pos[i] += (root->size[i] - root->style.padding[UIDimAxisX] - current->size[i])/2;
            }
        }
        UIPosition(current);
        current = current->next;
    }
}

static void UILayout(UINode *root) {
    UISizeHorizontal(root);
    UIGrowHorizontal(root);
    UISizeVertical(root);
    UIGrowVertical(root);
    UIPosition(root);
}

void UIDraw(UINode *root) {
    if (!root) return;

    if (root->drawProc) root->drawProc(root);

    UIDraw(root->firstChild);
    UIDraw(root->next);
}

void UIEnd(void) {
    // TODO: implement

    // Clear stale nodes
    for (usize i = 0; i < UI_HASHTABLE_SIZE; ++i) {
        UINode *current = currentState->hashTable[i].first;

        while (current) {
            if (current->lastFrame != currentState->frameNum) {
                DLLRemoveNP(currentState->hashTable[i].first, currentState->hashTable[i].last, current, hashNext, hashPrev);
                PoolFree(currentState->uiNodeFreeList, current);
            }
            current = current->hashNext;
        }
    }

    UILayout(currentState->root);
    UIDraw(currentState->root);
}

void UISetStyle(UIStyle style) {
    currentState->root->style = currentState->style = style;
}

void UIDrawTextProc(UINode *node) {
    DrawString((Vector2){node->pos[UIDimAxisX]+node->style.padding[UIDimAxisX], node->pos[UIDimAxisY]+node->style.padding[UIDimAxisY]+MeasureString(node->text).y},
               node->style.fontSize,
               node->text,
               node->style.textColor);
}

void UITextEx(String key, String text) {
    UINode *node = UICreateNode(key);

    node->dims[UIDimAxisX].kind = UIDimTextContent;
    node->dims[UIDimAxisY].kind = UIDimTextContent;

    node->drawProc = UIDrawTextProc;

    node->text = text;
}

UINode *UIContainerFit(String key, u32 flags) {
    UINode *node = UICreateNode(key);

    node->dims[UIDimAxisX].kind = UIDimChildrenSum;
    node->dims[UIDimAxisY].kind = UIDimChildrenSum;

    node->flags = flags;

    return node;
}

void UIDrawButtonProc(UINode *node) {
    b32 hover = IsPointInRect(GetMousePosition(), (Vector2){node->pos[UIDimAxisX], node->pos[UIDimAxisY]}, (Vector2){node->size[UIDimAxisX], node->size[UIDimAxisY]});
    b32 down = IsMouseButtonDown(MouseButtonLeft);

    if (hover && !down) GroupBegin();

    DrawRectangleEx((Vector2){node->pos[UIDimAxisX], node->pos[UIDimAxisY]},
                    (Vector2){node->size[UIDimAxisX], node->size[UIDimAxisY]},
                    node->style.roundness,
                    node->style.backgroundColor,
                    0);

    DrawRectangleOutlineEx((Vector2){node->pos[UIDimAxisX], node->pos[UIDimAxisY]},
                           (Vector2){node->size[UIDimAxisX], node->size[UIDimAxisY]},
                           node->style.roundness,
                           node->style.outlineWidth,
                           node->style.outlineColor,
                           node->glowStrength);

    DrawString((Vector2){node->pos[UIDimAxisX]+node->style.padding[UIDimAxisX], node->pos[UIDimAxisY]+node->style.padding[UIDimAxisY]+MeasureString(node->text).y},
               node->style.fontSize,
               node->text,
               node->style.textColor);

    if (hover && !down) GroupEnd();
}

b32 UIButton(String key, String text) {
    UINode *node = UICreateNode(key);

    node->dims[UIDimAxisX].kind = UIDimTextContent;
    node->dims[UIDimAxisY].kind = UIDimTextContent;
    node->text = text;

    node->drawProc = UIDrawButtonProc;

    b32 hover = IsPointInRect(GetMousePosition(), (Vector2){node->pos[UIDimAxisX], node->pos[UIDimAxisY]}, (Vector2){node->size[UIDimAxisX], node->size[UIDimAxisY]});
    b32 released = IsMouseButtonReleased(MouseButtonLeft);

    if (!currentState->mouseCaptured && hover) {
        node->glowStrength = 1;
    }

    return !currentState->mouseCaptured && hover && released;
}

void UIDrawCircleProc(UINode *node) {
    f32 radius = node->size[UIDimAxisX]/2;
    Vector2 pos = Vector2Add((Vector2){node->pos[UIDimAxisX], node->pos[UIDimAxisY]}, (Vector2){radius, radius});
    DrawCircleEx(pos, radius, node->style.backgroundColor, node->style.backgroundColor, node->glowStrength);
}

void UICircle(String key) {
    UINode *node = UICreateNode(key);

    node->dims[UIDimAxisX].kind = UIDimPixels;
    node->dims[UIDimAxisX].size = node->style.radialSize*2;
    node->dims[UIDimAxisY].kind = UIDimSameAsWidth;

    node->drawProc = UIDrawCircleProc;
}

void UIDrawCheckBox(UINode *node) {
    GroupBegin();

    Vector2 dims = (Vector2){node->size[UIDimAxisX], node->size[UIDimAxisY]};
    Vector2 p1 = (Vector2){node->pos[UIDimAxisX], node->pos[UIDimAxisY]};
    Vector2 p2 = Vector2Add(p1, dims);

    DrawRectangleEx(p1,
                    dims,
                    node->style.roundness,
                    node->style.backgroundColor,
                    0);

    DrawRectangleOutlineEx(p1,
                           dims,
                           node->style.roundness,
                           node->style.outlineWidth,
                           node->style.outlineColor,
                           node->glowStrength);

    if (node->value.x > 0) {
        DrawLineEx(p1, p2, node->style.outlineWidth,
                   node->style.outlineColor, node->style.outlineColor, 0);
        DrawLineEx((Vector2){p2.x, p1.y}, (Vector2){p1.x, p2.y}, node->style.outlineWidth,
                   node->style.outlineColor, node->style.outlineColor, 0);
    }

    GroupEnd();
}

b32 UICheckBox(String key) {
    UINode *node = UICreateNode(key);

    node->dims[UIDimAxisX].kind = UIDimPixels;
    node->dims[UIDimAxisX].size = node->style.checkBoxSize;
    node->dims[UIDimAxisY].kind = UIDimSameAsWidth;

    node->drawProc = UIDrawCheckBox;

    b32 hover = IsPointInRect(GetMousePosition(), (Vector2){node->pos[UIDimAxisX], node->pos[UIDimAxisY]}, (Vector2){node->size[UIDimAxisX], node->size[UIDimAxisY]});
    b32 released = IsMouseButtonReleased(MouseButtonLeft);
    b32 pressed = IsMouseButtonPressed(MouseButtonLeft);

    if (!currentState->mouseCaptured && hover) node->glowStrength = 1;
    else node->dragging = false;

    if (!currentState->mouseCaptured && hover && pressed) {
        node->dragging = true;
    }

    if (!currentState->mouseCaptured && hover && released && node->dragging) {
        node->dragging = false;
        if (node->value.x > 0)
            node->value.x = 0;
        else
            node->value.x = 1;
    }

    return node->value.x > 0;
}

void UIDraw2DPicker(UINode *node) {
    Vector2 dims = (Vector2){node->size[UIDimAxisX], node->size[UIDimAxisY]};
    Vector2 pos = (Vector2){node->pos[UIDimAxisX], node->pos[UIDimAxisY]};
    Vector2 selectorPos = Vector2Add(Vector2Scale(node->value, dims.x), pos);

    DrawRectangleGradientEx(pos, dims, node->style.roundness, node->cornerColors[0],
                            node->cornerColors[1], node->cornerColors[2], node->cornerColors[3], 0);

    GroupBegin();

    DrawCircleEx(selectorPos, node->style.radialSize, (Vector4){1,1,1,1}, (Vector4){1,1,1,1}, node->glowStrength);

    Vector4 colorMix = Vector42DLerp(node->cornerColors[0], node->cornerColors[1], node->cornerColors[2], node->cornerColors[3], node->value);

    DrawCircleEx(selectorPos, node->style.radialSize*0.5, colorMix, colorMix, 0);

    GroupEnd();
}

Vector2 UI2DPicker(String key, f32 width, Vector4 colorUL, Vector4 colorUR, Vector4 colorBL, Vector4 colorBR) {
    UINode *node = UICreateNode(key);

    node->dims[UIDimAxisX].kind = UIDimPixels; // TODO: This should be probably growing
    node->dims[UIDimAxisX].size = width;
    node->dims[UIDimAxisY].kind = UIDimSameAsWidth;

    node->drawProc = UIDraw2DPicker;

    node->cornerColors[0] = colorUL;
    node->cornerColors[1] = colorUR;
    node->cornerColors[2] = colorBL;
    node->cornerColors[3] = colorBR;

    Vector2 pos = {node->pos[UIDimAxisX], node->pos[UIDimAxisY]};

    Vector2 selectorPos = Vector2Add(Vector2Scale(node->value, width), pos);

    b32 hover = IsPointInCircle(GetMousePosition(), selectorPos, node->style.radialSize);
    b32 pressed = IsMouseButtonPressed(MouseButtonLeft);
    b32 released = IsMouseButtonReleased(MouseButtonLeft);

    if (!currentState->mouseCaptured && hover) node->glowStrength = 1;

    if (!node->dragging && hover && pressed && !currentState->mouseCaptured) {
        currentState->mouseCaptured = true;
        node->dragging = true;
        node->draggingOffset = Vector2Sub(selectorPos, GetMousePosition());
    }

    if (released && node->dragging) {
        currentState->mouseCaptured = false;
        node->dragging = false;
    }

    if (node->dragging) {
        node->value = Vector2Scale(Vector2Sub(Vector2Add(GetMousePosition(), node->draggingOffset), pos), 1/width);

        node->value.x = Clamp(node->value.x, 0, 1);
        node->value.y = Clamp(node->value.y, 0, 1);
    }

    return node->value;
}
