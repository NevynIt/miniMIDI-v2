#!/usr/bin/env bash
# Run after build.sh. Compile only the test translation unit for Arm, never a firmware image.
set -euo pipefail
cd "$(dirname "$0")/.."
driver=$PWD/r108/board
out=$PWD/build/r108
cd "$out/input/labs/apc-emulator"
common=(-std=c++20 -Os -I. -Iperformance -Ibuild/r101 -I../patchbay/include -I../sequencer/include
  -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti "$driver/example.cpp")
for cpu in cortex-m0plus cortex-m33; do
  arm-none-eabi-g++ -mthumb -mcpu="$cpu" "${common[@]}" -c -o "$out/$cpu.o"
  arm-none-eabi-size "$out/$cpu.o"
done
g++ "${common[@]}" ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp -o "$out/board"
"$out/board"
"$out/board" synth
echo 'Native streaming check passed with flash and synth.'
