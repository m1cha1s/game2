#version 460

layout(location = 0) in vec2 uv;
layout(location = 1) in vec3 normal;

layout(location = 2) in vec3 screen_light_dir;
layout(location = 3) in vec3 view_pos;
layout(location = 4) in vec3 frag_pos;

layout(location = 0) out vec4 fragColor;

layout(binding = 1) uniform sampler2D albedoTexture;

void main() {
    // fragColor = vec4(uv.xy, 0, 1);
    // fragColor = vec4((normal.xyz+vec3(1,1,1))/2, 1);
    
    vec3 light_color = vec3(1,1,1);

    float ambientStrength = 0.1;
    vec3 ambient = ambientStrength * light_color;

    float diff = max(dot(normal, screen_light_dir), 0);
    vec3 diffuse = diff * light_color;

    vec3 view_dir = normalize(view_pos - frag_pos);
    vec3 reflect_dir = reflect(-screen_light_dir, normal);

    float spec = pow(max(dot(view_dir, reflect_dir), 0), 32);
    float spec_strength = 10;

    vec3 specular = spec_strength * spec * light_color;

    vec3 object_color = texture(albedoTexture, uv).xyz;

    vec3 result = (ambient + specular + diffuse) * object_color;

    fragColor = vec4(result, 1);
}
