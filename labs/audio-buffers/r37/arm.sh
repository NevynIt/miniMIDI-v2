#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
for board in pico pico2; do
    test ! -e /tmp/minimidi-watch-20261219/STOP || exit 125
    b=build/r37/$board
    cmake -G Ninja -B "$b" -S r37 -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release > "$b.log" 2>&1 || { tail -25 "$b.log"; exit 1; }
    cmake --build "$b" -j4 >> "$b.log" 2>&1 || { tail -25 "$b.log"; exit 1; }
    arm-none-eabi-size "$b/lane.elf"
    arm-none-eabi-nm -S "$b/lane.elf" | grep -E 'r37_uid|capture$|__bss_end__|__StackBottom|__StackTop|__bss_start__|traces$'
    sha256sum "$b/lane.bin"
done
