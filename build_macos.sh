#!/bin/sh

glslc test.vert -o vert.spv -g
glslc test.frag -o frag.spv -g

clang platform_macos.c -o game2 -pipe -fno-strict-aliasing \
      -framework OpenGL -framework Cocoa -framework IOKit -g \
      -lvulkan
