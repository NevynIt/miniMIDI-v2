#!/usr/bin/env bash
# Offline native checks. Run build.sh first. No probe, USB or storage access.
set -euo pipefail
cd "$(dirname "$0")/.."
b="$PWD/build-sampler"
flags=(-std=c++20 -Iinclude -Isampler -I"$b" -I"$b/host" -DDSP_CORE_ONLY=1
       -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1
       -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1)
ulimit -c 0
c++ "${flags[@]}" -g -O1 -no-pie -fsanitize=address,undefined -fno-omit-frame-pointer \
    sampler/tests/core.cpp "$b/host/libdsp.a" -o "$b/core"
timeout 20s "$b/core"
c++ "${flags[@]}" -O3 -DR12_PAGES=112 sampler/tests/model.cpp "$b/host/libdsp.a" -o "$b/model"
if [[ -n "${1:-}" ]]; then
    "$b/model" "$1" 0 sampler/tests/page-us.txt
fi
if command -v arm-none-eabi-g++ >/dev/null; then
    for target in cortex-m0plus:56 cortex-m33:112; do
        cpu="${target%:*}"
        arm-none-eabi-g++ -mcpu="$cpu" -mthumb -O3 -fno-exceptions -fno-rtti \
            "${flags[@]}" -DR12_PAGES="${target#*:}" -c sampler/tests/footprint.cpp -o "$b/$cpu.o"
        arm-none-eabi-size "$b/$cpu.o"
    done
fi
