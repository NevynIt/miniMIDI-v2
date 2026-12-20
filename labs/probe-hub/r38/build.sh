#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP || exit 125
out="$PWD/build/r38"
mkdir -p "$out/upstream"
# Need only the immutable R37 record, wire types and schedule.
git -C ../.. archive 827357d5287d2acb5d210ab2d373a57d53906498 labs/audio-buffers/{src,r37} | tar -xf - -C "$out/upstream" --strip-components=2
python3 -B r38/inputs.py
g++ -std=c++20 -Wall -Wextra -Werror -I"$out" -I"$out/upstream/src" -I"$out/upstream/r37" r38/check.cpp -o "$out/check"
"$out/check"
for board in pico pico2; do
    d="$out/$board"
    cmake -G Ninja -B "$d" -S r38 -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release > "$d.log" 2>&1 || { tail -30 "$d.log"; exit 1; }
    cmake --build "$d" -j4 >> "$d.log" 2>&1 || { tail -32 "$d.log"; exit 1; }
    arm-none-eabi-size "$d/release.elf"
    sha256sum "$d/release.bin"
done
