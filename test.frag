#version 450

#define MAX_COMMAND_COUNT 256

layout(location = 0) in vec2 uv;

layout(location = 0) out vec4 outColor;

#include "renderer_defines.h"

struct DrawCmd {
    uint type;
    uint flags;
    float v1;
    float v2;
    vec2 p1;
    vec2 p2;
    vec4 color;
    vec4 color2;
};

layout(std140, binding=1) readonly buffer DrawCmdList {
    uint commandCount;
    DrawCmd commands[];
};

layout(binding=2) uniform sampler2D fontTexture;

float CircleSDF(vec2 center, float radius, vec2 samplePos) {
    return length(samplePos-center) - radius;
}

float LineSDF(vec2 p1, vec2 p2, float thickess, vec2 samplePos) {
    vec2 ba = p2 - p1;
    vec2 pa = samplePos - p1;

    float h = clamp(dot(pa,ba)/dot(ba,ba), 0, 1);
    return length(pa-h*ba) - thickess;
}

float RoundedRectSDF(vec2 pos, vec2 halfDims, vec4 roundeness, vec2 samplePos) {
    samplePos = samplePos - pos;
    roundeness.xy = (samplePos.x > 0.0) ? roundeness.xy : roundeness.zw;
    roundeness.x  = (samplePos.y > 0.0) ? roundeness.x  : roundeness.y;
    vec2 q = abs(samplePos) - halfDims + roundeness.x;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - roundeness.x;
}

float Map(float value, float inMin, float inMax, float outMin, float outMax) {
    return outMin + (outMax - outMin) * (value - inMin) / (inMax - inMin);
}

vec2 Map(vec2 value, vec2 inMin, vec2 inMax, vec2 outMin, vec2 outMax) {
    return outMin + (outMax - outMin) * (value - inMin) / (inMax - inMin);
}

void main() {
    vec4 color = vec4(0, 0, 0, 1);

    for (uint i = 0u; i < commandCount; i++) {
        float distance = 0;
        vec4 thingColor = commands[i].color;
        vec2 texcoord = vec2(0);

        if (commands[i].type == DRAW_CMD_CIRCLE) {
            distance = CircleSDF(commands[i].p1, commands[i].v1, uv);
        } else if (commands[i].type == DRAW_CMD_LINE) {
            distance = LineSDF(commands[i].p1, commands[i].p2, commands[i].v1, uv);
        } else if (commands[i].type == DRAW_CMD_ROUNDED_RECT) {
            vec2 halfDims = commands[i].p2/2;
            distance = RoundedRectSDF(commands[i].p1+halfDims, halfDims, commands[i].color2, uv);

            texcoord = (uv - commands[i].p1)/commands[i].p2;
        } else if (commands[i].type == DRAW_CMD_RECT_SUB_TEXTURE) {
            vec2 halfDims = commands[i].p2/2;
            distance = RoundedRectSDF(commands[i].p1+halfDims, halfDims, vec4(0), uv);

            texcoord = (uv - commands[i].p1)/commands[i].p2;
            texcoord = Map(texcoord, vec2(0), vec2(1), commands[i].color2.xy, commands[i].color2.zw);
        } else {
            continue;
        }

        if ((commands[i].flags & DRAW_CMD_FLAGS_ANNULAR) == DRAW_CMD_FLAGS_ANNULAR) {
            distance = abs(distance) - commands[i].v2;
        }

        if ((commands[i].flags & DRAW_CMD_FLAGS_USE_TEXTURE) == DRAW_CMD_FLAGS_USE_TEXTURE) {
            thingColor = texture(fontTexture, clamp(texcoord, 0, 1));
        }

        if ((commands[i].flags & DRAW_CMD_FLAGS_COLOR_SINGLE_COMPONENT) == DRAW_CMD_FLAGS_COLOR_SINGLE_COMPONENT) {
            thingColor = vec4(thingColor.xxxx);
        }

        if ((commands[i].flags & DRAW_CMD_FLAGS_TINT) == DRAW_CMD_FLAGS_TINT) {
            thingColor.xyz = mix(thingColor.xyz, commands[i].color.xyz, commands[i].color.w);
        }

        if ((commands[i].flags & DRAW_CMD_FLAGS_ALPHA_MASK) == DRAW_CMD_FLAGS_ALPHA_MASK) {
            thingColor.xyz = mix(color.xyz, thingColor.xyz, thingColor.w);
        }

        color = mix(color, thingColor, clamp(1-distance, 0, 1));
    }

    //if (a == 0) color = vec4(1, 0, 0, 1);
    //if (a == 1) color = vec4(0, 1, 0, 1);
    //if (a == 2) color = vec4(0, 0, 1, 1);


    outColor = color;
}