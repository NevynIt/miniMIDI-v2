#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p ../build-r23
g++ -std=c++20 -O2 -I../../audio-buffers/src test.cpp -o ../build-r23/recovery
../build-r23/recovery
g++ -std=c++20 -O2 ../../audio-buffers/src/render.cpp -o ../build-r23/render
../build-r23/render 2 | python3 verify.py
for board in pico pico2; do
    b=../build-r23/$board
    cmake -G Ninja -S . -B "$b" -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=$board
    cmake --build "$b" -j6
    arm-none-eabi-size "$b/recovery.elf"
done
