#ifndef _RENDERER_H
#define _RENDERER_H

#include "platform.h"

void RendererBegin();
void RendererEnd();

void RendererSubmitFrame();

#include "renderer_defines.h"

void SetGlowColor(Vector4 color);
void SetGlowDistance(f32 distance);

void GroupBegin(void);
void GroupEnd(void);

void DrawCircleEx(Vector2 pos, f32 radius, Vector4 colorInner, Vector4 colorOuter, f32 glowStrength);
void DrawRectangleEx(Vector2 pos, Vector2 dims, Vector4 roundness, Vector4 color, f32 glowStrength);
void DrawRectangleGradientEx(Vector2 pos, Vector2 dims, Vector4 roundness, Vector4 colorUL, Vector4 colorUR, Vector4 colorBL, Vector4 colorBR, f32 glowStrength);
void DrawRectangleOutlineEx(Vector2 pos, Vector2 dims, Vector4 roundness, f32 thickness, Vector4 color, f32 glowStrength);
void DrawRectangleOutlineGradientEx(Vector2 pos, Vector2 dims, Vector4 roundness, f32 thickness, Vector4 colorUL, Vector4 colorUR, Vector4 colorBL, Vector4 colorBR, f32 glowStrength);
void DrawLineEx(Vector2 p1, Vector2 p2, f32 width, Vector4 colorP1, Vector4 colorP2, f32 glowStrength);

Vector2 DrawCodepoint(Vector2 pos, f32 height, s32 codepoint, Vector4 color);
Vector2 MeasureCString(const char *cstr);
Vector2 MeasureString(String str);
void DrawCString(Vector2 pos, f32 size, const char *cstr, Vector4 color);
void DrawString(Vector2 pos, f32 size, String str, Vector4 color);

#endif