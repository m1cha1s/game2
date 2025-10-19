#ifndef _RENDERER_H
#define _RENDERER_H

#include "platform.h"

void RendererBegin();
void RendererEnd();

void RendererSubmitFrame();

#define DRAW_CMD_FLAGS_USE_TEXTURE 0x1

void DrawCircle(Vector2 pos, f32 radius, Vector4 color);
void DrawLine(Vector2 p1, Vector2 p2, f32 thickness, Vector4 color);
void DrawRoundedRect(Vector2 p1, Vector2 dims, Vector4 roundeness, Vector4 color, u32 flags);

#endif