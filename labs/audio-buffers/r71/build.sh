#!/bin/bash
# Builds both SRAM images and a native producer. Does not touch hardware.
set -euo pipefail
cd "$(dirname "$0")/.."
for s in /tmp/minimidi*/STOP;do test ! -e "$s" && test ! -L "$s" || exit 125;done
w=$PWD/build/r67; d=$w/build/r38; out=$PWD/build/r71
mkdir -p "$out"
bash r67/build.sh sim >"$out/model.log"
g++ -std=c++20 -Wall -Wextra -Werror -Ir67 -I"$w/up" -I"$w" -I"$d" -I"$d/upstream/src" -I"$d/upstream/r37" r71/plan.cpp -o "$out/plan"
for board in pico pico2; do
    dest="$out/$board"
    cmake -G Ninja -B "$dest" -S r71 -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release > "$dest.log" 2>&1 || { tail -30 "$dest.log"; exit 1; }
    cmake --build "$dest" -j4 >> "$dest.log" 2>&1 || { tail -32 "$dest.log"; exit 1; }
    arm-none-eabi-size "$dest/release.elf"
    sha256sum "$dest/release.bin"
done
