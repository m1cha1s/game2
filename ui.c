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
    node->key = key;
    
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
    
    currentState->root->flags |= UIFlagsDrawBackground;
    
    currentState->root->pos[UIDimAxisX] = pos.x;
    currentState->root->pos[UIDimAxisY] = pos.y;
    
    currentState->root->size[UIDimAxisX] = dims.x;
    currentState->root->size[UIDimAxisY] = dims.y;

    currentState->parent = currentState->root;
    
    /* UIPushParent(currentState->root); */
}

void UIPushParent(UINode *node) {
    currentState->parent = node;
}

void UIPopParent(void) {
    if (!currentState->parent->parent) return;
    currentState->parent = currentState->parent->parent;
}

static Vector2 MeasureString(String string, float size) {
    Vector2 dims = {0};
    Vector2 p = {0};
    float lineSpacing = 0.3*size;
    
    p.y += size;
    
    for (usize i = 0; i < string.length; ++i) {
        if (string.data[i] == '\n') {
            p.x = 0;
            p.y += size + lineSpacing;
            continue;
        }
        
        p.x += R_GetGlyphAdvance(string.data[i], size);
        
        dims.x = Max(dims.x, p.x);
    }    
    
    dims.y = p.y;
    return dims;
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

                b32 foundGrowingChild = false;
                
                while (child) {
                    if (child->dims[UIDimAxisX].kind == UIDimGrow)
                    {
                        current->dims[UIDimAxisX].kind = UIDimGrow;
                        foundGrowingChild = true;
                        break;
                    }
                    if ((current->flags & UIFlagsLayoutH) == UIFlagsLayoutH) {
                        ++childCount;
                        val += child->size[UIDimAxisX];
                    } else {
                        val = Max(val, child->size[UIDimAxisX]);
                    }
                    child = child->next;
                }
                
                if (!foundGrowingChild)
                {
                    current->size[UIDimAxisX] = val + 2*current->style.padding[UIDimAxisX] + (childCount ? (childCount-1)*current->style.childGap[UIDimAxisX] : 0);
                }
            } break;
            case UIDimSameAsWidth: {
                Assert(0);
            } break;
            default: break;
        }
        UISizeHorizontal(current);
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

                b32 foundGrowingChild = false;
                
                while (child) {
                    if (child->dims[UIDimAxisY].kind == UIDimGrow)
                    {
                        current->dims[UIDimAxisY].kind = UIDimGrow;
                        foundGrowingChild = true;
                        break;
                    }
                    if ((current->flags & UIFlagsLayoutH) == UIFlagsLayoutH) {
                        val = Max(val, child->size[UIDimAxisY]);
                    } else {
                        ++childCount;
                        val += child->size[UIDimAxisY];
                    }
                    child = child->next;
                }

                if (!foundGrowingChild)
                {
                    current->size[UIDimAxisY] = val + 2*current->style.padding[UIDimAxisY] + (childCount ? (childCount-1)*current->style.childGap[UIDimAxisY] : 0);
                }
            } break;
            case UIDimSameAsWidth: {
                current->size[UIDimAxisY] = current->size[UIDimAxisX];
            } break;
            default: break;
        }
        UISizeVertical(current);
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
            if (IsBitSet(root->flags, UIFlagsLayoutUV)) {
                float width = root->size[i] - 2*root->style.padding[i];
                float value = i == 0 ? root->value.x : root->value.y;
                float position = pos[i] + root->style.padding[i] + Lerp(0, width, value);
                if (IsBitSet(root->flags, UIFlagsAlignCenter)) {
                    position -= current->size[i]/2;
                }
                
                current->pos[i] = position;
            } else {
                current->pos[i] = pos[i];
                b32 h = IsBitSet(root->flags, UIFlagsLayoutH);
                if ((h && (i == UIDimAxisX)) || ((!h) && (i == UIDimAxisY))) {
                    pos[i] += current->size[i] + root->style.childGap[i];
                } else if (IsBitSet(root->flags, UIFlagsAlignCenter) && (root->size[i] - 2*root->style.padding[i]) >= current->size[i]){
                    current->pos[i] += (root->size[i] - 2*root->style.padding[i] - current->size[i])/2;
                }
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

static void DrawText(Vector2 pos, float size, String string, Vector4 tint) {
    Vector2 p = pos;
    float lineSpacing = 0.3*size;
    
    for (usize i = 0; i < string.length; ++i) {
        if (string.data[i] == '\n') {
            p.x = pos.x;
            p.y += size + lineSpacing;
            continue;
        }
        
        p = R_DrawCodepoint(p, string.data[i], size, tint);
    }
}

void UIDraw(UINode *root) {
    if (!root) return;
    
    if (root->size[UIDimAxisX] > 0|| root->size[UIDimAxisY] > 0) {
        Vector2 pos = {root->pos[UIDimAxisX], root->pos[UIDimAxisY]};
        Vector2 dims = {root->size[UIDimAxisX], root->size[UIDimAxisY]};
        
        if (!IsBitSet(root->flags, UIFlagsDrawNoClip)) {
            Vector4 clipRect = {pos.x, pos.y, pos.x+dims.x, pos.y+dims.y};
            if (root->glowStrength > 0)
            {
                f32 glowDist = GetGlowDistance();
                clipRect.x -= glowDist;
                clipRect.y -= glowDist;
                clipRect.z += glowDist;
                clipRect.w += glowDist;
            }

            PushClipRect(clipRect);
        }
        
        if (IsBitSet(root->flags, UIFlagsDrawGroupped)) GroupBegin();
        
        if (IsBitSet(root->flags, UIFlagsDrawBackground)) {
            DrawRectangleEx(pos, dims, root->style.roundness, root->style.backgroundColor, root->glowStrength);
        }
        
        if (IsBitSet(root->flags, UIFlagsDrawGradient)) {
            DrawRectangleGradientEx(pos, dims, root->style.roundness, root->cornerColors[0], root->cornerColors[1], root->cornerColors[2], root->cornerColors[3], root->glowStrength);
        }
        
        if (IsBitSet(root->flags, UIFlagsDrawText)) {
            float fontOffset = root->style.fontSize - R_GetFontBaseline(root->style.fontSize);
            
            Vector2 pos = (Vector2){
                root->pos[UIDimAxisX] + root->style.padding[UIDimAxisX],
                root->pos[UIDimAxisY] + root->style.padding[UIDimAxisY]+fontOffset
            };
            
            float lineSpacing = 0.3*root->style.fontSize;
            String string = root->text;
            Vector2 p = pos;
            
            for (usize i = 0; i < string.length+1; ++i) {
                if (IsBitSet(root->flags, UIFlagsDrawCursor) && i == root->cursor) {
                    DrawLineEx((Vector2){p.x, p.y-fontOffset},
                               (Vector2){p.x, p.y-fontOffset+root->style.fontSize},
                               root->style.outlineWidth,
                               root->style.outlineColor,
                               root->style.outlineColor,
                               root->glowStrength
                               );
                }
                
                if (i < string.length) {
                    if (string.data[i] == '\n') {
                        p.x = pos.x;
                        p.y += root->style.fontSize + lineSpacing;
                        continue;
                    }
                    
                    p = R_DrawCodepoint(p, string.data[i], root->style.fontSize, root->style.textColor);
                }
            }
        }
        
        
        if (IsBitSet(root->flags, UIFlagsDrawBorder)) {
            Vector2 pos = {root->pos[UIDimAxisX], root->pos[UIDimAxisY]};
            Vector2 dims = {root->size[UIDimAxisX], root->size[UIDimAxisY]};
            DrawRectangleOutlineEx(pos, dims, root->style.roundness, root->style.outlineWidth, root->style.outlineColor, root->glowStrength);
        }
        
        if (IsBitSet(root->flags, UIFlagsDrawGroupped)) GroupEnd();
        
        UIDraw(root->firstChild);
        
        if (!IsBitSet(root->flags, UIFlagsDrawNoClip)) {
            PopClipRect();
        }            
    }
    
    UIDraw(root->next);
}

void UIEnd(void) {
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

void UITextEx(String key, String text) {
    UINode *node = UICreateNode(key);
    
    node->dims[UIDimAxisX].kind = UIDimTextContent;
    node->dims[UIDimAxisY].kind = UIDimTextContent;
    
    node->flags = UIFlagsDrawText;
    
    node->text = text;
}

UINode *UIContainerFit(String key, u32 flags) {
    UINode *node = UICreateNode(key);
    
    node->dims[UIDimAxisX].kind = UIDimChildrenSum;
    node->dims[UIDimAxisY].kind = UIDimChildrenSum;
    
    node->flags = flags;
    
    return node;
}

UINode *UIContainerGrow(String key, u32 flags) {
    UINode *node = UICreateNode(key);
    
    node->dims[UIDimAxisX].kind = UIDimChildrenSum;
    node->dims[UIDimAxisY].kind = UIDimChildrenSum;
    
    if (IsBitSet(flags, UIFlagsLayoutH)) {
        node->dims[UIDimAxisX].kind = UIDimGrow;
    } else {
        node->dims[UIDimAxisY].kind = UIDimGrow;
    }
    
    node->flags = flags;
    
    return node;
}

b32 UIButton(String key, String text) {
    UINode *node = UICreateNode(key);
    
    node->dims[UIDimAxisX].kind = UIDimTextContent;
    node->dims[UIDimAxisY].kind = UIDimTextContent;
    node->text = text;
    
    node->flags |= UIFlagsDrawBackground | UIFlagsDrawBorder | UIFlagsDrawText;
    
    b32 hover = IsPointInRect(GetMousePosition(), (Vector2){node->pos[UIDimAxisX], node->pos[UIDimAxisY]}, (Vector2){node->size[UIDimAxisX], node->size[UIDimAxisY]});
    b32 released = IsMouseButtonReleased(MouseButtonLeft);
    b32 down = IsMouseButtonDown(MouseButtonLeft);
    
    if (!currentState->inputCaptured && hover) {
        node->glowStrength = 1;
        if (!down) {
            node->flags |= UIFlagsDrawGroupped;
        }
    }
    
    return !currentState->inputCaptured && hover && released;
}

void UICircle(String key) {
    UINode *node = UICreateNode(key);
    
    node->dims[UIDimAxisX].kind = UIDimPixels;
    node->dims[UIDimAxisX].size = node->style.radialSize*2;
    node->dims[UIDimAxisY].kind = UIDimSameAsWidth;
    
    node->flags |= UIFlagsDrawBackground;
    
    node->style.roundness.x = node->style.radialSize;
    node->style.roundness.y = node->style.radialSize;
    node->style.roundness.z = node->style.radialSize;
    node->style.roundness.w = node->style.radialSize;
}

b32 UICheckBox(String key) {
    UINode *node = UICreateNode(key);
    
    node->dims[UIDimAxisX].kind = UIDimPixels;
    node->dims[UIDimAxisX].size = node->style.checkBoxSize;
    node->dims[UIDimAxisY].kind = UIDimSameAsWidth;

    node->flags |= UIFlagsDrawBackground | UIFlagsDrawBorder;// | UIFlagsDrawNoClip;
    
    b32 hover = IsPointInRect(GetMousePosition(), (Vector2){node->pos[UIDimAxisX], node->pos[UIDimAxisY]}, (Vector2){node->size[UIDimAxisX], node->size[UIDimAxisY]});
    b32 released = IsMouseButtonReleased(MouseButtonLeft);
    b32 pressed = IsMouseButtonPressed(MouseButtonLeft);
    
    if (!currentState->inputCaptured && hover) node->glowStrength = 1;
    else {
        node->glowStrength = 0;
        node->active = false;
    }
    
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

    if (node->value.x > 0)
    {
        node->style.backgroundColor = node->style.outlineColor;
    }
    
    return node->value.x > 0;
}

Vector2 UI2DPicker(String key, f32 width, Vector4 colorUL, Vector4 colorUR, Vector4 colorBL, Vector4 colorBR) {
    UINode *node = UICreateNode(key);
    
    if (width == 0)
        node->dims[UIDimAxisX].kind = UIDimGrow;
    else {
        node->dims[UIDimAxisX].kind = UIDimPixels;
        node->dims[UIDimAxisX].size = width;
    }
    node->dims[UIDimAxisY].kind = UIDimSameAsWidth;
    
    node->cornerColors[0] = colorUL;
    node->cornerColors[1] = colorUR;
    node->cornerColors[2] = colorBL;
    node->cornerColors[3] = colorBR;
    
    node->style.padding[UIDimAxisX] = 0;
    node->style.padding[UIDimAxisY] = 0;
    
    node->flags |= UIFlagsDrawGradient | UIFlagsLayoutUV | UIFlagsAlignCenter | UIFlagsDrawNoClip;
    
    Vector2 pos = {node->pos[UIDimAxisX], node->pos[UIDimAxisY]};
    
    Vector2 selectorPos = Vector2Add(Vector2Scale(node->value, node->size[UIDimAxisX]), pos);
    
    Vector4 colorMix = Vector42DLerp(node->cornerColors[0], node->cornerColors[1], node->cornerColors[2], node->cornerColors[3], node->value);
    
    UIPushParent(node);
    
    UINode *selector = UICreateNode(TempStringFmt("%.*s Selector", SFmt(key)));
    
    selector->dims[UIDimAxisX].kind = UIDimPixels;
    selector->dims[UIDimAxisX].size = selector->style.radialSize*2;
    selector->dims[UIDimAxisY].kind = UIDimSameAsWidth;
    
    selector->flags |= UIFlagsDrawBackground | UIFlagsDrawBorder | UIFlagsDrawGroupped | UIFlagsDrawNoClip;
    selector->style.backgroundColor = colorMix;
    selector->style.outlineColor = (Vector4){1,1,1,1};
    
    selector->style.roundness.x = selector->style.radialSize;
    selector->style.roundness.y = selector->style.radialSize;
    selector->style.roundness.z = selector->style.radialSize;
    selector->style.roundness.w = selector->style.radialSize;
    
    UIPopParent();
    
    b32 hover = IsPointInCircle(GetMousePosition(), selectorPos, node->style.radialSize);
    b32 hoverRect = IsPointInRect(GetMousePosition(), pos, (Vector2){node->size[UIDimAxisX], node->size[UIDimAxisY]});
    b32 pressed = IsMouseButtonPressed(MouseButtonLeft);
    b32 released = IsMouseButtonReleased(MouseButtonLeft);
    
    if (!currentState->inputCaptured && hover) selector->glowStrength = 1;
    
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

static usize GetIndexAtOffset(String string, float size, Vector2 offset) {
    Vector2 pos = {0};
    usize lineNo = 0;
    b32 lineOk = false;
    usize lineNoOk = 0;
    float lineSpace = 0.3*size;
    
    float baseline = R_GetFontBaseline(size);
    
    for (usize i = 0; i < string.length; ++i) {
        if (string.data[i] == '\n') {
            ++lineNo;
            pos.x = 0;
        }
        
        float glyphAdvance = R_GetGlyphAdvance(string.data[i], size);
        
        pos.x += glyphAdvance;
        glyphAdvance *= 0.5;
        
        if ( lineOk && lineNo != lineNoOk ) return i;
        if ( size + lineNo*(size + lineSpace) > offset.y ) {
            lineOk = true;
            lineNoOk = lineNo;
        }
        if ( lineOk && pos.x - glyphAdvance > offset.x ) return i;
    }
    return string.length;
}

String UITextField(String key) {
    UINode *node = UICreateNode(key);
    
    node->dims[UIDimAxisX].kind = UIDimGrow;
    node->dims[UIDimAxisY].kind = UIDimTextContent;
    node->dims[UIDimAxisY].minSize = node->style.fontSize;
    
    node->flags |= UIFlagsDrawBackground | UIFlagsDrawBorder | UIFlagsDrawText | UIFlagsDrawGroupped | UIFlagsDrawCursor;
    
    Vector2 pos = {node->pos[UIDimAxisX], node->pos[UIDimAxisY]};
    Vector2 dims = {node->size[UIDimAxisX], node->size[UIDimAxisY]};
    
    b32 hover = IsPointInRect(GetMousePosition(), pos, dims);
    b32 pressed = IsMouseButtonPressed(MouseButtonLeft);
    b32 down = IsMouseButtonDown(MouseButtonLeft);
    
    if (!node->active && !currentState->inputCaptured && hover) node->glowStrength = 1;
    
    usize possibleCursorIndex = 0;
    if (hover && (pressed || down)) {
        Vector2 offset = Vector2Sub(GetMousePosition(), Vector2Add(pos, (Vector2){node->style.padding[UIDimAxisX], node->style.padding[UIDimAxisY]}));
        offset.x = Max(offset.x, 0);
        offset.y = Max(offset.y, 0);
        
        possibleCursorIndex = GetIndexAtOffset(node->text, node->style.fontSize, offset);
    }
    
    if (!currentState->inputCaptured && !node->active && hover && pressed) {
        currentState->inputCaptured = true;
        node->active = true;
        
        Vector2 offset = Vector2Sub(GetMousePosition(), Vector2Add(pos, (Vector2){node->style.padding[UIDimAxisX], node->style.padding[UIDimAxisY]}));
        offset.x = Max(offset.x, 0);
        offset.y = Max(offset.y, 0);
        node->cursor = possibleCursorIndex;
        
        node->cursor = Clamp(node->cursor, 0, ArrayLen(node->editableString));
    }
    
    if (node->active) {
        KeyEvent ev = {0};
        
        if (hover && (pressed || down)) {
            Vector2 offset = Vector2Sub(GetMousePosition(), Vector2Add(pos, (Vector2){node->style.padding[UIDimAxisX], node->style.padding[UIDimAxisY]}));
            offset.x = Max(offset.x, 0);
            offset.y = Max(offset.y, 0);
            node->cursor = possibleCursorIndex;
            node->text = (String){.data = node->editableString, .length = ArrayLen(node->editableString)};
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
                if (ArrayLen(node->editableString) && node->cursor>0) {
                    --node->cursor;
                    ArrayRemove(node->editableString, node->cursor);
                }
            } else if (ev.key == KeyDelete && ev.pressed) {
                if (node->cursor < ArrayLen(node->editableString) && ArrayLen(node->editableString)-node->cursor) {
                    ArrayRemove(node->editableString, node->cursor);
                }
            } else if (ev.key == KeyLeft && ev.pressed) {
                if (node->cursor > 0) {
                    --node->cursor;
                }
            } else if (ev.key == KeyRight && ev.pressed) {
                ++node->cursor;
            } else if (ev.pressed){
                ArrayInsert(node->editableString, node->cursor, (u8)ev.codepoint);
                ++node->cursor;
            }
            node->cursor = Clamp(node->cursor, 0, ArrayLen(node->editableString));
            node->text = (String){.data = node->editableString, .length = ArrayLen(node->editableString)};
        }
    }
    
    node->text = (String){.data = node->editableString, .length = ArrayLen(node->editableString)};
    
    return node->text;
}

void WindowBegin(UIWindow *window) {
    currentWindow = window;

    UIBegin(&currentWindow->state, currentWindow->pos, currentWindow->dims);
    UISetStyle(currentWindow->style);
}

void WindowEnd(void) {
    UIEnd();
}
