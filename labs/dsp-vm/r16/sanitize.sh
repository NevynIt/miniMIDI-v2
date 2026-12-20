#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
b=build-r16
c++ -std=c++20 -I"$b" -Ir16 -Iinclude -Iinclude/dsp -I../audio-buffers/src \
    -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 \
    -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DDSP_NATIVE_CHAIN=1 \
    -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all \
    r16/host.cpp r16/engine.cpp r16/fused.cpp "$b/vm.cpp" src/program.cpp -o "$b/sanitize"
python3 -B r16/offline.py sanitize
