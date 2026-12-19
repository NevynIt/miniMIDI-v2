#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
for board in pico pico2; do
    b=build-r22/$board
    mkdir -p "$b"
    python3 tools/fm_table.py "$b/fm.inc"
    python3 tools/table.py "$b/sine.inc" 1 16
    cmake -G Ninja -S spread -B "$b" -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=$board
    cmake --build "$b" -j6
    arm-none-eabi-size "$b/spread.elf"
done
