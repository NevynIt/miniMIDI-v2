#!/bin/bash
set -eu
mkdir -p build
/opt/emsdk/upstream/bin/clang --target=wasm32 -std=c11 -Oz -fno-builtin -nostdlib -Idep panel.c dep/control.c demo.c -Wl,--no-entry,--export=begin,--export=step,--export=field,--strip-all -o build/panel.wasm
