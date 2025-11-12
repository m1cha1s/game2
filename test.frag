#version 450

#define MAX_COMMAND_COUNT 256

layout(location = 0) in vec2 uv;

layout(location = 0) out vec4 outColor;

#include "renderer_defines.h"

struct DrawCmd {
    uint type;

    float glowDistance;
    float glowStrength;

    vec2 positions[2];
    vec2 dimensions;

    vec4 glowColor;

    vec4 colors[4];
    vec4 radii;
    vec4 texCoords;
};

struct Tile { 
    uint base;
    uint count;
};

layout(std430, binding=3) readonly buffer TileMetadata {
    vec2 resolution;
    vec2 tileDims;
    uint tileStride;
    uint tileMask;
    float tileMaskGain;
    float tileMaskOpacity;
};

layout(std430, binding=4) readonly buffer TileList {
    Tile tiles[];
};

layout(std430, binding=5) readonly buffer TileToCmdList {
    uint cmdIndices[];
};

layout(std430, binding=1) readonly buffer DrawCmdList {
    DrawCmd commands[];
};

layout(binding=2) uniform sampler2D fontTexture;
layout(input_attachment_index=0, set=0, binding=6) uniform subpassInput colorInput;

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
    vec4 color = vec4(subpassLoad(colorInput).rgb, 1);
    vec4 color2 = vec4(0);

    bool clipEn = false;
    vec2 clipMin = vec2(0);
    vec2 clipMax = vec2(0);

    float minDistance = 0;
    float maxShade = 0;

    bool inGroup = false;
    bool groupPixel = false;

    vec2 tileCoords = ceil(uv/tileDims);
    uint tileIdx = uint(tileCoords.x)-1+tileStride*(uint(tileCoords.y)-1);
    Tile tile = tiles[tileIdx];

    if (tileMask == 1) {
        float opCount = tile.count != 0 ? tileMaskGain/float(tile.count) : 1;
        color2 = vec4(1-opCount, 0, 0, tileMaskOpacity);
    }

//    uint j = clamp(uint(uv.x/100), 0, commandCount);
//    outColor = vec4(float(commands[j].type)/5, 0, 0, 1);

    for (uint j = 0; j < tile.count; j++) {
        uint i = cmdIndices[j+tile.base];

        float distance = 0;
        vec3 distGrad = vec3(0);
        vec2 gradient = vec2(0);
        vec4 thingColor = vec4(0);
        vec2 texcoord = vec2(0);
        float shadeBlend = 0;

        vec2 colorUV = vec2(0);

        if (commands[i].type == DrawCmdCircle) {
            distGrad = CircleSDF(commands[i].positions[0], commands[i].radii.x, uv);
            colorUV.x = distGrad.x / commands[i].radii.x;
        } else if (commands[i].type == DrawCmdLine) {
            distGrad = LineSDF(commands[i].positions[0], commands[i].positions[1], commands[i].dimensions.x, uv);
//            vec2 lineDir = commands[i].positions[1] - commands[i].positions[0];
//            colorUV.x =
        } else if (commands[i].type == DrawCmdRect
                   || commands[i].type == DrawCmdRectWithTexture
                   || commands[i].type == DrawCmdRectLoop
                   || commands[i].type == DrawCmdRectWithFont) {
            vec2 halfDims = commands[i].dimensions/2;
            distGrad = RoundedRectSDF(commands[i].positions[0]+halfDims, halfDims, commands[i].radii, uv);

            texcoord = (uv - commands[i].positions[0]-commands[i].positions[1].x)/(commands[i].dimensions+2*-commands[i].positions[1].x);
            colorUV = texcoord;
        } else if (commands[i].type == DrawCmdGroupBegin) {
            inGroup = true;
            groupPixel = false;
            continue;
        } else if (commands[i].type == DrawCmdGroupEnd) {
            inGroup = false;
            continue;
        } else if (commands[i].type == DrawCmdSetClip) {
            clipEn = true;
            clipMin = commands[i].positions[0];
            clipMax = commands[i].positions[1];
        } else {
//            color = vec4(commands[i].type == 2 ? 1 : 0, 0, 0, 1);
//            color = vec4(commands[0].type == 2 ? 1 : 0, 0, 0, 1);
            continue;
        }

        if (clipEn && (clipMin.x > uv.x || clipMin.y > uv.y || clipMax.x < uv.x || clipMax.y < uv.y)) {
            continue;
        }

//        color = vec4(distGrad.x/100, 0, 0, 1);
//        break;

        texcoord = Map(texcoord, vec2(0), vec2(1), commands[i].texCoords.xy, commands[i].texCoords.zw);

        distance = distGrad.x;
        gradient = distGrad.yz;

//        float vx = 0.8;
//        float vy = 0.8;
//        colorUV.x = colorUV.x < vx ? Map(colorUV.x, 0, vx, 0, 0.5) : Map(colorUV.x, vx, 1, 0.5, 1);
//        colorUV.y = colorUV.y < vy ? Map(colorUV.y, 0, vy, 0, 0.5) : Map(colorUV.y, vy, 1, 0.5, 1);

        vec4 uvColorUpMix = mix(commands[i].colors[0], commands[i].colors[1], colorUV.x);
        vec4 uvColorBottomMix = mix(commands[i].colors[2], commands[i].colors[3], colorUV.x);

        vec4 uvColor = mix(uvColorUpMix, uvColorBottomMix, colorUV.y);
//        vec4 uvColor = vec4(colorUV.y,colorUV.x,0,1);

        vec2 lightDir = vec2(0.5,0.5);

        if (commands[i].type == DrawCmdRectLoop) {
            distance = abs(distance) - commands[i].positions[1].x;
        }

        if (commands[i].type == DrawCmdRectWithTexture) {
            uvColor = texture(fontTexture, clamp(texcoord, 0, 1));
        }

        if (commands[i].type == DrawCmdRectWithFont) {
            vec4 texColor = texture(fontTexture, clamp(texcoord, 0, 1)).xxxx;
            uvColor.xyz = mix(color.xyz, uvColor.xyz, texColor.w);
        }

        if (i == 0) {
            minDistance = distance;
        } else {
            minDistance = min(minDistance, distance);
        }

        if (inGroup && (distance <= 0)) {
            groupPixel = true;
        }

        float blend = clamp(1-distance, 0, 1);
//        float shadeValue = clamp(dot(shadowFlip ? -lightDir : lightDir, gradient), 0, 1);
//        float highlightValue = clamp(dot(shadowFlip ? lightDir : -lightDir, gradient), 0, 1);
//        vec4 shadeColor = vec4(thingColor.xyz * (1-shadeValue), 1);
//        vec4 highlightColor = clamp(vec4(thingColor.xyz * (2*(highlightValue)), 1), 0, 1);

        vec4 glowColor = commands[i].glowColor;
        float glowMask = clamp(distance / commands[i].glowDistance, 0, 1);

//        thingColor = mix(thingColor, shadeColor, shadeBlend * shadeValue);
//        thingColor = mix(thingColor, highlightColor, shadeBlend * highlightValue);
        if (!inGroup || (inGroup && !groupPixel))
            color = mix(color, glowColor, (1-glowMask)*commands[i].glowStrength);
        color = mix(color, uvColor, blend*uvColor.w);
//        color = mix(color, vec4(texcoord, 0, 1), blend);
    }

//    color = mix(color, vec4(0.3,0.3,0.3,1), maxShade);

//    color.xyz = color.xyz * maxShade;

    outColor = vec4(mix(color.xyz, color2.xyz, color2.w), color.w);
}
