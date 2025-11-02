#ifndef _RENDERER_H
#define _RENDERER_H

/*

  TODO:
  - Move the font operations out of the renderer, make the renderer only manage the glyph atlas and cache

 */

#include "platform.h"

void RendererBegin();
void RendererEnd();

void RendererSubmitFrame();

#include "renderer_defines.h"

void SetTileMaskEn(b32 en);
void SetTileMaskGain(f32 gain);
void SetTileMaskOpacity(f32 opacity);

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
Vector2 MeasureCString(const char *cstr, f32 height);
Vector2 MeasureStringEx(String str, f32 height, f32 lineSpace, f32 maxWidth);
Vector2 MeasureString(String str, f32 height);
Vector2 GetCharOffsetEx(String str, f32 height, f32 lineSpace, f32 maxWidth, usize idx);
Vector2 GetCharOffset(String str, f32 height, usize idx);
usize GetIndexAtOffsetEx(String str, f32 height, f32 lineSpace, f32 maxWidth, Vector2 offset);
usize GetIndexAtOffset(String str, f32 height, Vector2 offset);
void DrawCString(Vector2 pos, f32 size, const char *cstr, Vector4 color);
void DrawStringEx(Vector2 pos, f32 size, f32 lineSpace, f32 maxWidth, String str, Vector4 color);
void DrawString(Vector2 pos, f32 size, String str, Vector4 color);
float GetBaseline(float fontSize);

// TODO: Add a different font option.
Vector2 R_DrawCodepoint(Vector2 position, u32 codepoint, f32 size, Vector4 tint);
Vector2 R_GetGlyphDimensions(u32 codepoint, f32 size);
f32 R_GetGlyphAdvance(u32 codepoint, f32 size);
f32 R_GetFontBaseline(f32 size);

#endif
