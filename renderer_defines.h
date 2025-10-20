#ifndef _RENDERER_FLAGS_H
#define _RENDERER_FLAGS_H

#define DRAW_CMD_CIRCLE           0
#define DRAW_CMD_LINE             1
#define DRAW_CMD_ROUNDED_RECT     2
#define DRAW_CMD_RECT_SUB_TEXTURE 3

#define DRAW_CMD_FLAGS_USE_TEXTURE            (1u<<0)
#define DRAW_CMD_FLAGS_COLOR_SINGLE_COMPONENT (1u<<1)
#define DRAW_CMD_FLAGS_SHADOW                 (1u<<2)
#define DRAW_CMD_FLAGS_ALPHA_MASK             (1u<<3)
#define DRAW_CMD_FLAGS_TINT                   (1u<<4)
#define DRAW_CMD_FLAGS_ANNULAR                (1u<<5)
#define DRAW_CMD_FLAGS_SHADOW_FLIP            (1u<<6)

#endif