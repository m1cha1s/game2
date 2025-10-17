#version 450

layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;

layout(location = 0) out vec2 uv;

layout(binding=0) uniform ResulotionBuffer {
    vec2 u_resolution;
};

void main() {
    gl_Position = vec4(a_pos, 0.0, 1.0);
    uv = a_uv*u_resolution;
}