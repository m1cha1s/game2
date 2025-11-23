#ifndef _RENDERER_H
#define _RENDERER_H

#include "platform.h"

void RendererBegin();
void RendererEnd();

void R_BeginFrame();
void R_EndFrame();

#include "renderer_defines.h"

void SetModelMatrix(Matrix4x4 m);
void SetViewMatrix(Matrix4x4 m);
void SetProjectionMatrix(Matrix4x4 m);

void SetTileMaskEn(b32 en);
void SetTileMaskGain(f32 gain);
void SetTileMaskOpacity(f32 opacity);

void SetGlowColor(Vector4 color);
void SetGlowDistance(f32 distance);
f32 GetGlowDistance(void);

void GroupBegin(void);
void GroupEnd(void);

void DrawCircleEx(Vector2 pos, f32 radius, Vector4 colorInner, Vector4 colorOuter, f32 glowStrength);
void DrawRectangleEx(Vector2 pos, Vector2 dims, Vector4 roundness, Vector4 color, f32 glowStrength);
void DrawRectangleGradientEx(Vector2 pos, Vector2 dims, Vector4 roundness, Vector4 colorUL, Vector4 colorUR, Vector4 colorBL, Vector4 colorBR, f32 glowStrength);
void DrawRectangleOutlineEx(Vector2 pos, Vector2 dims, Vector4 roundness, f32 thickness, Vector4 color, f32 glowStrength);
void DrawRectangleOutlineGradientEx(Vector2 pos, Vector2 dims, Vector4 roundness, f32 thickness, Vector4 colorUL, Vector4 colorUR, Vector4 colorBL, Vector4 colorBR, f32 glowStrength);
void DrawLineEx(Vector2 p1, Vector2 p2, f32 width, Vector4 colorP1, Vector4 colorP2, f32 glowStrength);
void PushClipRect(Vector4 rect);
void PopClipRect(void);

// TODO: Add a different font option.
Vector2 R_DrawCodepoint(Vector2 position, u32 codepoint, f32 size, Vector4 tint);
Vector2 R_GetGlyphDimensions(u32 codepoint, f32 size);
f32 R_GetGlyphAdvance(u32 codepoint, f32 size);
f32 R_GetFontBaseline(f32 size);

typedef struct {
    String string;
    u64 hash;
} r_key_t;

r_key_t r_key_from_string(String str);

void r_draw_model(r_key_t key);

#endif
