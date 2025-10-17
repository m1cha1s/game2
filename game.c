#include "platform.h"

#define GL_SILENCE_DEPRECATION
#define GLAD_GL_IMPLEMENTATION
#include "glad/gl.h"
#include <OpenGL/GL.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

int GL_CompileShader(const char *path, int type) {
    int shader = -1;

    usize size = 0;
    u8 *src = LoadFile(path, &size);
    if (!src) return -1;

    shader = glCreateShader((GLenum)type);
    glShaderSource(shader, 1, (const GLchar**)&src, (GLsizei*)&size);
    glCompileShader(shader);

    int success;
    ssize infoLogSize;
    char infoLog[512];
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(shader, sizeof(infoLog), (GLsizei*)&infoLogSize, infoLog);
        printf("%.*s\n", (int)infoLogSize, infoLog);
        free(src);
        return -1;
    }

    free(src);
    return shader;
}

int LoadShader(const char *vertex, const char *fragment) {
    int prog = glCreateProgram();

    if (vertex) {
        int v = GL_CompileShader(vertex, GL_VERTEX_SHADER);
        if (v < 0) return -1;
        glAttachShader(prog, v);
    }
    if (fragment) {
        int f = GL_CompileShader(fragment, GL_FRAGMENT_SHADER);
        if (f < 0) return -1;
        glAttachShader(prog, f);
    }

    glLinkProgram(prog);

    int success;
    ssize infoLogSize;
    char infoLog[512];
    glGetProgramiv(prog, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(prog, sizeof(infoLog), (GLsizei*)&infoLogSize, infoLog);
        printf("%.*s\n", (int)infoLogSize, infoLog);
        return -1;
    }

    return prog;
}

#define DRAW_CMD_NOOP 0
#define DRAW_CMD_CIRCLE 1

// typedef struct {
//     u32 kind;
//     f32 v1;
//     Vector2 p1, p2;
// } DrawCmd;

// GLuint vao, vbo;
// int shad;

// GLuint commandBuffer = 0;
// DrawCmd *cmdList;
// usize capacity = 0;
// usize length = 0;

void GameInit(void)
{
    // gladLoaderLoadGL();

    // cmdList = malloc(sizeof(DrawCmd)*128);
    // capacity = 128;

    // glGenVertexArrays(1, &vao);
    // glBindVertexArray(vao);

    // const float triangle[] = {
    //         -1, 1, 0, 0,
    //         -1, -3, 0, 2,
    //         3, 1, 2, 0,
    // };

    // glGenBuffers(1, &vbo);
    // glBindBuffer(GL_ARRAY_BUFFER, vbo);
    // glBufferData(GL_ARRAY_BUFFER, sizeof(triangle), triangle, GL_STATIC_DRAW);

    // glVertexAttribPointer(0, 2, GL_FLOAT, false, 4*sizeof(float), (void*)0);
    // glVertexAttribPointer(1, 2, GL_FLOAT, false, 4*sizeof(float), (void*)(2*sizeof(float)));

    // glEnableVertexAttribArray(0);
    // glEnableVertexAttribArray(1);

    // glBindVertexArray(0);

    // glGenBuffers(1, &commandBuffer);
    // glBindBuffer(GL_UNIFORM_BUFFER, commandBuffer);
    // glBufferData(GL_UNIFORM_BUFFER, sizeof(DrawCmd)*128, NULL, GL_DYNAMIC_DRAW);
    // glBindBuffer(GL_UNIFORM_BUFFER, 0);

    // printf("fdsd\n");

    // shad = LoadShader("vertex_shader.glsl", "fragment_shader.glsl");

    // if (shad < 0) exit(1);

    // printf("bjbj\n");
}

void GameUpdateAndRender(FrameInfo *info)
{
//    f64 timerino = (f64)info->currentTimeNs/1e9f;
    // glViewport(0, 0, info->resolution.x, info->resolution.y);
    // glClearColor(0, 0, 0, 1);
    // glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // printf("tyuj\n");

    // glUseProgram(shad);

    // int loc = glGetUniformLocation(shad, "uResolution");
    // glUniform2f(loc, info->resolution.x, info->resolution.y);

    // printf("asd\n");
    // GLuint idx = glGetUniformBlockIndex(shad, "DrawCmdList");
    // printf("%d\n", idx);
    // glUniformBlockBinding(shad, idx, 0);

    // glBindBufferBase(GL_UNIFORM_BUFFER, 0, commandBuffer);

    // glBindVertexArray(vao);

    // glDrawArrays(GL_TRIANGLES, 0, 3);
}