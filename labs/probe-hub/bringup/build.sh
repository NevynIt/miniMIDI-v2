#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export SOURCE_DATE_EPOCH=1797811200
for board in pico r9_weact; do
    out="build/r9/$board"
    cmake -G Ninja -B "$out" -S bringup -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release
    cmake --build "$out" -j6
    arm-none-eabi-size "$out"/bench_link.elf
    picotool info -a "$out"/bench_link.uf2
    sha256sum "$out"/bench_link.uf2
done
