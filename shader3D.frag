#version 460

layout(location = 0) in vec2 uv;
layout(location = 1) in vec3 normal;

layout(location = 0) out vec4 fragColor;

layout(binding = 1) uniform sampler2D albedoTexture;

void main() {
    fragColor = vec4(uv.xy, 0, 1);
    fragColor = vec4((normal.xyz+vec3(1,1,1))/2, 1);
    fragColor = vec4(texture(albedoTexture, uv).xyz, 1);
}
