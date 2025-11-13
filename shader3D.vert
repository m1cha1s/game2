#version 460

layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in vec3 a_normal;

layout(location = 0) out vec2 uv;
layout(location = 1) out vec3 normal;

layout(location = 2) out vec3 screen_light_dir;
layout(location = 3) out vec3 view_pos;
layout(location = 4) out vec3 frag_pos;

layout(push_constant) uniform uMVP {
    mat4 model;
    mat4 view;
    mat4 projection;
};

void main() {
    mat4 view_model = view * model;
    mat4 i_view_model_t = transpose(inverse(model));
    mat4 proj_view_model = projection * view_model;

    vec3 light_dir = normalize(vec3(1, -1, 1));
    // screen_light_dir = normalize(vec3((view * vec4(light_dir, 1)).xyz));
    screen_light_dir = light_dir;

    vec4 fpos = model * vec4(a_pos, 1);

    frag_pos = fpos.xyz;

    gl_Position = projection * view * fpos;

    uv = a_uv;
    normal = vec3((i_view_model_t * vec4(a_normal, 1)).xyz);
    // normal = a_normal;
    view_pos = inverse(view)[3].xyz;
}
