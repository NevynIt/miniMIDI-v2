#!/bin/bash
set -eu
mkdir -p build
python3 decode.py
/opt/emsdk/upstream/bin/clang --target=wasm32 -std=c11 -Oz -fno-builtin -nostdlib -Ifixture/include pixel.c trace.c fixture/runner.c -Wl,--no-entry,--export=capture,--export=wire,--export=info,--export=color,--export=submit,--export=reset,--export=tick,--strip-all -o build/pixel.wasm
