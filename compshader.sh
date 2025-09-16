#!/bin/bash

./shadercRelease \
    -f shadersLocal/vs_quad.sc \
    -o shadersLocal/vs_quad.bin \
    --type v \
    --platform linux \
    --profile spirv \
    -i ../bgfx/src

./shadercRelease \
    -f shadersLocal/fs_quad.sc \
    -o shadersLocal/fs_quad.bin \
    --type f \
    --platform linux \
    --profile spirv \
    -i ../bgfx/src

./shadercRelease \
    -f shadersLocal/post.sc \
    -o shadersLocal/post.bin \
    --type f \
    --platform linux \
    --profile spirv \
    -i ../bgfx/src
