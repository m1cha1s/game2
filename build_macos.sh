#!/bin/sh

glslc test.vert -o vert.spv -g
glslc test.frag -o frag.spv -g

glslc shader3D.vert -o shader3D.vert.spv -g
glslc shader3D.frag -o shader3D.frag.spv -g

if [ "$1" == "validation" ]; then
    clang platform_macos.c -o game2 -pipe -fno-strict-aliasing \
          -framework Metal -framework Cocoa -framework IOKit -framework IOSurface -framework CoreImage -framework QuartzCore -lc++ -g -DVK_VALIDATION \
          -lvulkan
elif [ "$1" == "release" ]; then
    clang platform_macos.c -o game2 -pipe -fno-strict-aliasing \
          -framework Metal -framework Cocoa -framework IOKit -framework IOSurface -framework CoreImage -framework QuartzCore -lc++ -O2 \
          -Iexternal/MoltenVK/include external/MoltenVK/static/MoltenVK.xcframework/macos-arm64_x86_64/libMoltenVK.a \
          -DMVK_CONFIG_LOG_LEVEL=0
else
    clang platform_macos.c -o game2 -pipe -fno-strict-aliasing \
          -framework Metal -framework Cocoa -framework IOKit -framework IOSurface -framework CoreImage -framework QuartzCore -lc++ -g \
          -Iexternal/MoltenVK/include external/MoltenVK/static/MoltenVK.xcframework/macos-arm64_x86_64/libMoltenVK.a
fi;


