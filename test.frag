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
};

layout(std140, set=1, binding=1) uniform DrawCmdList {
    uint commandCount;
    DrawCmd commands[MAX_COMMAND_COUNT];
};

float CircleSDF(vec2 center, float radius, vec2 samplePos) {
    return length(samplePos-center) - radius;
}

void main() {
    vec4 color = vec4(0, 0, 0, 1);

    //uint a = 0;
    for (uint i = 0u; i < commandCount; i++) {
        //a++;

        float distance = CircleSDF(commands[i].p1, commands[i].v1, uv);
        color = mix(color, commands[i].color, clamp(1-distance, 0, 1));
    }

    //if (a == 0) color = vec4(1, 0, 0, 1);
    //if (a == 1) color = vec4(0, 1, 0, 1);
    //if (a == 2) color = vec4(0, 0, 1, 1);


    outColor = color;
}