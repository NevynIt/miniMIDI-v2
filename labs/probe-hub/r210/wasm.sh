#!/bin/bash
set -eu
mkdir -p build
"${WASM_CC:-/opt/emsdk/upstream/bin/clang}" --target=wasm32 -Oz -std=c11 -nostdlib -fno-builtin -Iinclude control.c demo.c \
 -Wl,--no-entry,--export=begin,--export=step,--export=field,--export=size,--export=length,--strip-all -o build/controls.wasm
