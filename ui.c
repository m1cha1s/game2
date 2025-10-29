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

void UIDrawRoot(UINode *node) {
    Vector2 pos = {node->pos[UIDimAxisX], node->pos[UIDimAxisY]};
    Vector2 dims = {node->size[UIDimAxisX], node->size[UIDimAxisY]};
    DrawRectangleEx(pos, dims, node->style.roundness, node->style.backgroundColor, 0);
    DrawRectangleOutlineEx(pos, dims, node->style.roundness, node->style.outlineWidth, node->style.outlineColor, 0);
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

    currentState->root->drawProc = UIDrawRoot;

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
                current->size[UIDimAxisX] = MeasureString(current->text, current->style.fontSize).x + 2*current->style.padding[UIDimAxisX];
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
            case UIDimGrow: {
                UISizeHorizontal(current);
            } break;
            case UIDimSameAsWidth: {
                Assert(0);
            } break;
            default: break;
        }
        current = current->next;
    }
}

static void UIGrowHorizontal(UINode *root) {
    UINode *current = root->firstChild;

    usize childCount = 0;
    usize growableCount = 0;
    f32 nonGrowableSize = 0;

    while (current) {
        ++childCount;
        switch (current->dims[UIDimAxisX].kind) {
            case UIDimGrow: {
                if (IsBitSet(root->flags, UIFlagsLayoutH)) {
                    ++growableCount;
                }
            } break;
            default: {
                if (IsBitSet(root->flags, UIFlagsLayoutH)) {
                    nonGrowableSize += current->size[UIDimAxisX];
                }
            } break;
        }

        current = current->next;
    }

    if (!growableCount) growableCount = 1;

    current = root->firstChild;

    f32 sizeForChild = (root->size[UIDimAxisX] - 2*root->style.padding[UIDimAxisX] - (childCount-1)*root->style.childGap[UIDimAxisX] - nonGrowableSize) / growableCount;

    while (current) {
        switch (current->dims[UIDimAxisX].kind) {
            case UIDimGrow: {
                current->size[UIDimAxisX] = sizeForChild;
            } break;
            default: {
            } break;
        }

        UIGrowHorizontal(current);

        current = current->next;
    }
}

static void UISizeVertical(UINode *root) {
    if (!root) return;

    UINode *current = root->firstChild;

    while (current) {
        switch (current->dims[UIDimAxisY].kind) {
            case UIDimPixels: {
                current->size[UIDimAxisY] = current->dims[UIDimAxisY].size;
            } break;
            case UIDimTextContent: {
                f32 lineGap = 0.3*current->style.fontSize;
                f32 baseline = MeasureString(S("H"), current->style.fontSize).y;
                usize lines = 1;
                for (usize i = 0; i < current->text.length; ++i) {
                    if (current->text.data[i] == '\n') lines++;
                }
                current->size[UIDimAxisY] = Max(lines*baseline+(lineGap*(lines-1)), current->dims[UIDimAxisY].minSize) + 2*current->style.padding[UIDimAxisY];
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
                UISizeVertical(current);
            } break;
            default: break;
        }
        current = current->next;
    }
}

static void UIGrowVertical(UINode *root) {
    UINode *current = root->firstChild;

    usize childCount = 0;
    usize growableCount = 0;
    f32 nonGrowableSize = 0;

    while (current) {
        ++childCount;
        switch (current->dims[UIDimAxisY].kind) {
            case UIDimGrow: {
                if (!IsBitSet(root->flags, UIFlagsLayoutH)) {
                    ++growableCount;
                }
            } break;
            default: {
                if (!IsBitSet(root->flags, UIFlagsLayoutH)) {
                    nonGrowableSize += current->size[UIDimAxisY];
                }
            } break;
        }

        current = current->next;
    }

    if (!growableCount) growableCount = 1;

    current = root->firstChild;

    f32 sizeForChild = (root->size[UIDimAxisY] - 2*root->style.padding[UIDimAxisY] - (childCount-1)*root->style.childGap[UIDimAxisY] - nonGrowableSize) / growableCount;

    while (current) {
        switch (current->dims[UIDimAxisY].kind) {
            case UIDimGrow: {
                current->size[UIDimAxisY] = sizeForChild;
            } break;
            default: {
            } break;
        }

        UIGrowVertical(current);

        current = current->next;
    }
}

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
            } else if (IsBitSet(root->flags, UIFlagsAlignCenter) && (root->size[i] - 2*root->style.padding[i]) >= current->size[i]){
                current->pos[i] += (root->size[i] - 2*root->style.padding[i] - current->size[i])/2;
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

    if (root->size[UIDimAxisX] > 0|| root->size[UIDimAxisY] > 0) {
        if (root->drawProc) root->drawProc(root);
        UIDraw(root->firstChild);
    }

    UIDraw(root->next);
}

void UIEnd(void) {
    for (usize i = 0; i < UI_HASHTABLE_SIZE; ++i) {
        UINode *current = currentState->hashTable[i].first;

        while (current) {
            if (current->lastFrame != currentState->frameNum) {
                DLLRemoveNP(currentState->hashTable[i].first, currentState->hashTable[i].last, current, hashNext, hashPrev);
                printf("Puriging %lu\n", current->hash);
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
    float fontOffset = node->style.fontSize-GetBaseline(node->style.fontSize);

    DrawString((Vector2){node->pos[UIDimAxisX]+node->style.padding[UIDimAxisX], node->pos[UIDimAxisY]+node->style.padding[UIDimAxisY]+fontOffset},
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

void UIDrawRect(UINode *node) {
    Vector2 pos = {node->pos[UIDimAxisX], node->pos[UIDimAxisY]};
    Vector2 dims = {node->size[UIDimAxisX], node->size[UIDimAxisY]};
    DrawRectangleOutlineEx(pos, dims, node->style.roundness, node->style.outlineWidth, node->style.outlineColor, 0);
}

UINode *UIContainerFit(String key, u32 flags) {
    UINode *node = UICreateNode(key);

    node->dims[UIDimAxisX].kind = UIDimChildrenSum;
    node->dims[UIDimAxisY].kind = UIDimChildrenSum;

    node->flags = flags;

//    node->drawProc = UIDrawRect;

    return node;
}

UINode *UIContainerGrow(String key, u32 flags) {
    UINode *node = UICreateNode(key);

    node->dims[UIDimAxisX].kind = UIDimChildrenSum;
    node->dims[UIDimAxisY].kind = UIDimChildrenSum;

//    node->drawProc = UIDrawRect;

    if (IsBitSet(flags, UIFlagsLayoutH)) {
        node->dims[UIDimAxisX].kind = UIDimGrow;
    } else {
        node->dims[UIDimAxisY].kind = UIDimGrow;
    }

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

    float fontOffset = node->style.fontSize-GetBaseline(node->style.fontSize);

    DrawString((Vector2){node->pos[UIDimAxisX]+node->style.padding[UIDimAxisX], node->pos[UIDimAxisY]+node->style.padding[UIDimAxisY]+fontOffset},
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

    if (!currentState->inputCaptured && hover) {
        node->glowStrength = 1;
    }

    return !currentState->inputCaptured && hover && released;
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

    if (!currentState->inputCaptured && hover) node->glowStrength = 1;
    else node->active = false;

    if (!currentState->inputCaptured && hover && pressed) {
        node->active = true;
    }

    if (!currentState->inputCaptured && hover && released && node->active) {
        node->active = false;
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

    DrawCircleEx(selectorPos, node->style.radialSize*0.7, colorMix, colorMix, 0);

    GroupEnd();
}

Vector2 UI2DPicker(String key, f32 width, Vector4 colorUL, Vector4 colorUR, Vector4 colorBL, Vector4 colorBR) {
    UINode *node = UICreateNode(key);

    if (width == 0)
        node->dims[UIDimAxisX].kind = UIDimGrow; // TODO: This should be probably growing
    else {
        node->dims[UIDimAxisX].kind = UIDimPixels;
        node->dims[UIDimAxisX].size = width;
    }
    node->dims[UIDimAxisY].kind = UIDimSameAsWidth;

    node->drawProc = UIDraw2DPicker;

    node->cornerColors[0] = colorUL;
    node->cornerColors[1] = colorUR;
    node->cornerColors[2] = colorBL;
    node->cornerColors[3] = colorBR;

    Vector2 pos = {node->pos[UIDimAxisX], node->pos[UIDimAxisY]};

    Vector2 selectorPos = Vector2Add(Vector2Scale(node->value, node->size[UIDimAxisX]), pos);

    b32 hover = IsPointInCircle(GetMousePosition(), selectorPos, node->style.radialSize);
    b32 hoverRect = IsPointInRect(GetMousePosition(), pos, (Vector2){node->size[UIDimAxisX], node->size[UIDimAxisY]});
    b32 pressed = IsMouseButtonPressed(MouseButtonLeft);
    b32 released = IsMouseButtonReleased(MouseButtonLeft);

    if (!currentState->inputCaptured && hover) node->glowStrength = 1;

    if (!node->active && hover && pressed && !currentState->inputCaptured) {
        currentState->inputCaptured = true;
        node->active = true;
        node->draggingOffset = Vector2Sub(selectorPos, GetMousePosition());
    }

    if (!node->active && hoverRect && pressed && !currentState->inputCaptured) {
        currentState->inputCaptured = true;
        node->active = true;
        node->draggingOffset = (Vector2){0};
    }

    if (released && node->active) {
        currentState->inputCaptured = false;
        node->active = false;
    }

    if (node->active) {
        node->value = Vector2Scale(Vector2Sub(Vector2Add(GetMousePosition(), node->draggingOffset), pos), 1/node->size[UIDimAxisX]);

        node->value.x = Clamp(node->value.x, 0, 1);
        node->value.y = Clamp(node->value.y, 0, 1);
    }

    return node->value;
}

void UIDrawTextFieldProc(UINode *node) {
    Vector2 pos = {node->pos[UIDimAxisX], node->pos[UIDimAxisY]};
    Vector2 dims = {node->size[UIDimAxisX], node->size[UIDimAxisY]};

    GroupBegin();

    DrawRectangleEx(pos, dims, node->style.roundness, node->style.backgroundColor, 0);
    DrawRectangleOutlineEx(pos, dims, node->style.roundness, node->style.outlineWidth, node->style.outlineColor, node->glowStrength);

    GroupEnd();

    float fontOffset = node->style.fontSize-GetBaseline(node->style.fontSize);

    DrawString((Vector2){node->pos[UIDimAxisX]+node->style.padding[UIDimAxisX], node->pos[UIDimAxisY]+node->style.padding[UIDimAxisY]+fontOffset},
               node->style.fontSize,
               node->text,
               node->style.textColor);

    Vector2 p1 = Vector2Add(pos, (Vector2){node->style.padding[UIDimAxisX], node->style.padding[UIDimAxisY]});

    p1 = Vector2Add(p1, node->value);

    Vector2 p2 = pos;

    p2.x = p1.x;
    p2.y = p1.y + MeasureString(S("H"), node->style.fontSize).y;

    Vector4 cursorColor = {1,1,1,1};

    if (node->active) DrawLineEx(p1, p2, node->style.outlineWidth, cursorColor, cursorColor, 0);
}


String UITextField(String key) {
    UINode *node = UICreateNode(key);

    node->dims[UIDimAxisX].kind = UIDimGrow;
    node->dims[UIDimAxisY].kind = UIDimTextContent;
    node->dims[UIDimAxisY].minSize = MeasureString(S("H"), node->style.fontSize).y;

    node->drawProc = UIDrawTextFieldProc;

    Vector2 pos = {node->pos[UIDimAxisX], node->pos[UIDimAxisY]};
    Vector2 dims = {node->size[UIDimAxisX], node->size[UIDimAxisY]};

    b32 hover = IsPointInRect(GetMousePosition(), pos, dims);
    b32 pressed = IsMouseButtonPressed(MouseButtonLeft);
    b32 down = IsMouseButtonDown(MouseButtonLeft);

    if (!node->active && hover) node->glowStrength = 1;

    if (!currentState->inputCaptured && !node->active && hover && pressed) {
        currentState->inputCaptured = true;
        node->active = true;

        Vector2 offset = Vector2Sub(GetMousePosition(), Vector2Add(pos, (Vector2){node->style.padding[UIDimAxisX], node->style.padding[UIDimAxisY]}));
        offset.x = Max(offset.x, 0);
        offset.y = Max(offset.y, 0);
        node->cursor = GetIndexAtOffset(node->text, node->style.fontSize, offset);

        node->cursor = Clamp(node->cursor, 0, node->editableString.length); // TODO: Handle the cursor
    }

    if (node->active) {
        KeyEvent ev = {0};

        if (hover && (pressed || down)) {
            Vector2 offset = Vector2Sub(GetMousePosition(), Vector2Add(pos, (Vector2){node->style.padding[UIDimAxisX], node->style.padding[UIDimAxisY]}));
            offset.x = Max(offset.x, 0);
            offset.y = Max(offset.y, 0);
            node->cursor = GetIndexAtOffset(node->text, node->style.fontSize, offset);
            node->text = (String){.data = node->editableString.data, .length = node->editableString.length};
            node->value = GetCharOffset(node->text, node->style.fontSize, node->cursor);
        }

        if (!hover && pressed) {
            currentState->inputCaptured = false;
            node->active = false;
        }

        while ((ev = GetKeyEvent()).valid) {
            if (ev.key == KeyEscape) {
                currentState->inputCaptured = false;
                node->active = false;
            } else if (ev.key == KeyBackspace && ev.pressed) {
                if (node->editableString.length && node->cursor>0) {
                    --node->cursor;
                    ArrayRemove(node->editableString, node->cursor);
                }
            } else if (ev.key == KeyDelete && ev.pressed) {
                if (node->cursor < node->editableString.length && node->editableString.length-node->cursor) ArrayRemove(node->editableString, node->cursor);
            } else if (ev.key == KeyLeft && ev.pressed) {
                if (node->cursor > 0) --node->cursor;
            } else if (ev.key == KeyRight && ev.pressed) {
                ++node->cursor;
            } else if (ev.pressed){
                ArrayInsert(node->editableString, node->cursor, (u8)ev.codepoint);
                ++node->cursor;
            }
            node->cursor = Clamp(node->cursor, 0, node->editableString.length);
            node->text = (String){.data = node->editableString.data, .length = node->editableString.length};
            node->value = GetCharOffset(node->text, node->style.fontSize, node->cursor);
        }
        // TODO: handle the keyboard/mouse input
    }

    node->text = (String){.data = node->editableString.data, .length = node->editableString.length};

    return node->text;
}
