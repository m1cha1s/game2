#!/bin/sh

glslc test.vert -o vert.spv
glslc test.frag -o frag.spv

clang platform_macos.c -o game2 -pipe -fno-strict-aliasing \
      -framework OpenGL -framework Cocoa -framework IOKit -g \
      -lvulkan
