#version 330 core

in vec2 aPos;
in vec2 aUV;

out vec2 UV;

uniform vec2 uResolution;

void main() {
    UV = aUV * uResolution;
    gl_Position = vec4(aPos.xy, 0, 1);
}
