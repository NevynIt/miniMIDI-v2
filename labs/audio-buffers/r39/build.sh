#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
out="$PWD/build/r39"
mkdir -p "$out/logs"
for board in pico pico2; do
    d="$out/$board"
    cmake -S r39 -B "$d" -G Ninja -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release >"$d.log" 2>&1 || { tail -16 "$d.log";exit 1; }
    cmake --build "$d" -j6 >>"$d.log" 2>&1 || { grep -C1 'error:' "$d.log" | cut -c1-200 | head -38; tail -6 "$d.log" | cut -c1-200;exit 1; }
    arm-none-eabi-size "$d/turn.elf"
    sha256sum "$d/turn.bin"
done
