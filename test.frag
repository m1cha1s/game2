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

vec3 CircleSDF(vec2 center, float radius, vec2 samplePos) {
    vec2 p = samplePos-center;
    float l = length(p);
    return vec3(l-radius, p/l);
}

vec3 LineSDF(vec2 p1, vec2 p2, float thickess, vec2 samplePos) {
    vec2 ba = p2 - p1;
    vec2 pa = samplePos - p1;
    float h = clamp(dot(pa,ba)/dot(ba,ba), 0, 1);
    vec2 q = pa-h*ba;
    float d = length(q);
    return vec3(d-thickess, q/d);
}

vec3 RoundedRectSDF(vec2 pos, vec2 halfDims, vec4 roundeness, vec2 samplePos) {
    samplePos = samplePos - pos;
    roundeness.xy = (samplePos.x > 0.0) ? roundeness.xy : roundeness.zw;
    float r  = (samplePos.y > 0.0) ? roundeness.x  : roundeness.y;

    vec2 w = abs(samplePos)-(halfDims-r);
    vec2 s = vec2(samplePos.x<0.0?-1:1, samplePos.y<0.0?-1:1);

    float g = max(w.x,w.y);
    vec2 q = max(w,0.0);
    float l = length(q);

    return vec3((g>0.0)?l-r:g-r, s*((g>0.0)?q/l : ((w.x>w.y)?vec2(1,0):vec2(0,1))));
}

float Map(float value, float inMin, float inMax, float outMin, float outMax) {
    return outMin + (outMax - outMin) * (value - inMin) / (inMax - inMin);
}

vec2 Map(vec2 value, vec2 inMin, vec2 inMax, vec2 outMin, vec2 outMax) {
    return outMin + (outMax - outMin) * (value - inMin) / (inMax - inMin);
}

float TruncFallof( float x, float m )
{
    x /= m;
    return (x-2.0)*x+1.0;
}

float Tone( float x, float k )
{
    return (k+1.0)/(1.0+k*x);
}

float ExpStep( float x, float n )
{
    return exp2( -exp2(n)*pow(x,n) );
}

void main() {
    vec4 color = vec4(0, 0, 0, 1);

    float minDistance = 0;
    float maxShade = 0;

    for (uint i = 0u; i < commandCount; i++) {
        float distance = 0;
        vec3 distGrad = vec3(0);
        vec2 gradient = vec2(0);
        vec4 thingColor = commands[i].color;
        vec2 texcoord = vec2(0);
        float shadeBlend = 0;

        if (commands[i].type == DRAW_CMD_CIRCLE) {
            distGrad = CircleSDF(commands[i].p1, commands[i].v1, uv);
        } else if (commands[i].type == DRAW_CMD_LINE) {
            distGrad = LineSDF(commands[i].p1, commands[i].p2, commands[i].v1, uv);
        } else if (commands[i].type == DRAW_CMD_ROUNDED_RECT) {
            vec2 halfDims = commands[i].p2/2;
            distGrad = RoundedRectSDF(commands[i].p1+halfDims, halfDims, commands[i].color2, uv);

            texcoord = (uv - commands[i].p1)/commands[i].p2;
        } else if (commands[i].type == DRAW_CMD_RECT_SUB_TEXTURE) {
            vec2 halfDims = commands[i].p2/2;
            distGrad = RoundedRectSDF(commands[i].p1+halfDims, halfDims, vec4(0), uv);

            texcoord = (uv - commands[i].p1)/commands[i].p2;
            texcoord = Map(texcoord, vec2(0), vec2(1), commands[i].color2.xy, commands[i].color2.zw);
        } else {
            continue;
        }

        distance = distGrad.x;
        gradient = distGrad.yz;

        vec2 lightDir = vec2(0.5,0.5);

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

        if ((commands[i].flags & DRAW_CMD_FLAGS_SHADOW) == DRAW_CMD_FLAGS_SHADOW) {
//        if (false) {
            shadeBlend = clamp(Map(-distance, 20, 0, 0, 1), 0, 1);
//            shadeBlend = Tone(shadeBlend, );
//            shadeBlend *= shadeBlend;
            shadeBlend = 1-ExpStep(shadeBlend, 10);
        }

        bool shadowFlip = (commands[i].flags & DRAW_CMD_FLAGS_SHADOW_FLIP) == DRAW_CMD_FLAGS_SHADOW_FLIP;

        if (i == 0) {
            minDistance = distance;
        } else {
            minDistance = min(minDistance, distance);
        }

        float blend = clamp(1-distance, 0, 1);
        float shadeValue = clamp(dot(shadowFlip ? -lightDir : lightDir, gradient), 0, 1);
        float highlightValue = clamp(dot(shadowFlip ? lightDir : -lightDir, gradient), 0, 1);
        vec4 shadeColor = vec4(thingColor.xyz * (1-shadeValue), 1);
        vec4 highlightColor = clamp(vec4(thingColor.xyz * (2*(highlightValue)), 1), 0, 1);

        thingColor = mix(thingColor, shadeColor, shadeBlend * shadeValue);
        thingColor = mix(thingColor, highlightColor, shadeBlend * highlightValue);
        color = mix(color, thingColor, blend*thingColor.w);
//        color = mix(color, vec4(shadeValue, shadeBlend, 0, 1), blend);
    }

//    color = mix(color, vec4(0.3,0.3,0.3,1), maxShade);

//    color.xyz = color.xyz * maxShade;

    outColor = color;
}