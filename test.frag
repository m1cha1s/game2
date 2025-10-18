#version 450

#define MAX_COMMAND_COUNT 256

layout(location = 0) in vec2 uv;

layout(location = 0) out vec4 outColor;

struct DrawCmd {
    uint type;
    float v1;
    vec2 p1;
    vec2 p2;
    vec4 color;
    vec4 color2;
};

layout(std140, set=1, binding=1) readonly buffer DrawCmdList {
    uint commandCount;
    DrawCmd commands[];
};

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

void main() {
    vec4 color = vec4(0, 0, 0, 1);

    for (uint i = 0u; i < commandCount; i++) {
        float distance = 0;
        if (commands[i].type == 0) {
            distance = CircleSDF(commands[i].p1, commands[i].v1, uv);
        } else if (commands[i].type == 1) {
            distance = LineSDF(commands[i].p1, commands[i].p2, commands[i].v1, uv);
        } else if (commands[i].type == 2) {
            distance = RoundedRectSDF(commands[i].p1, commands[i].p2, commands[i].color2, uv);
        } else {
            continue;
        }
        color = mix(color, commands[i].color, clamp(1-distance, 0, 1));
    }

    //if (a == 0) color = vec4(1, 0, 0, 1);
    //if (a == 1) color = vec4(0, 1, 0, 1);
    //if (a == 2) color = vec4(0, 0, 1, 1);


    outColor = color;
}