#ifndef _RENDERER_H
#define _RENDERER_H

#include "platform.h"

void RendererBegin();
void RendererEnd();

void RendererSubmitFrame();

#include "renderer_defines.h"

void DrawCircle(Vector2 pos, f32 radius, Vector4 color);
void DrawLine(Vector2 p1, Vector2 p2, f32 thickness, Vector4 color);
void DrawRoundedRect(Vector2 p1, Vector2 dims, Vector4 roundeness, Vector4 color, u32 flags);
void DrawCodepoint(Vector2 *pos, float height, s32 codepoint, Vector4 color);
void DrawCStr(Vector2 pos, float height, const char *cstr, Vector4 color);
Vector2 MeasureCStr(const char *cstr);
void DrawRoundedRectLoop(Vector2 p1, Vector2 dims, Vector4 roundeness, Vector4 color, f32 loopWidth, u32 flags);

#endif