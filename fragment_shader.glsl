#version 330 core

in vec2 UV;

out vec4 fragColor;

//#define DRAW_CMD_NOOP 0
//#define DRAW_CMD_CIRCLE 1

struct DrawCmd {
    uint kind;
    float v1;
    vec2 p1, p2;
};

layout(std140) uniform DrawCmdList {
    DrawCmd commands[];
};

//layout (std140) uniform DrawCmdIdxList {
//    uint idecies[];
//};
//
//struct Tile {
//    uint start;
//    uint count;
//};
//
//layout (std140) uniform TileList {
//    Tile tiles[];
//};

float CircleSDF(vec2 center, float radius, vec2 samplePos) {
    return length(samplePos-center) - radius;
}

void main() {
    vec4 color = vec4(0,0,0,0);
    vec4 sdfColor = vec4(1,0,0,1);

    for (int i = 0; i < commands.length(); ++i) {
        if (commands[i].kind == 1u) {
            float distance = CircleSDF(commands[i].p1, commands[i].v1, UV);
            color = mix(color, sdfColor, clamp(1-distance, 0, 1));
        }
    }

    fragColor = color;
}
