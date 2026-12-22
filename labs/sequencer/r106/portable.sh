#!/usr/bin/env bash
# Build the one-clock example, excluding all desktop trace storage.
set -euo pipefail
cd "$(dirname "$0")/.."
out=build/r106/r105
apc=$out/apc-emulator
flags=(-std=c++20 -Os -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections
  -Wall -Wextra -Werror -Iinclude -I"$apc" -I"$apc/build/r101" -I"$out/patchbay/include"
  -DAPC_LIVE_SAMPLES=1 -DAPC_R105=1 -DPATCHBAY_FIXED16=1)
files=(r106/portable.cpp src/{editor,player,transport,record}.cpp "$out/patchbay/src/engine.cpp")
"${CXX:-g++}" "${flags[@]}" "${files[@]}" -o "$out/portable"
"$out/portable"
for cpu in cortex-m33 cortex-m0plus; do
  dir="$out/$cpu"
  mkdir -p "$dir"
  for f in "${files[@]}"; do
    arm-none-eabi-g++ -mcpu="$cpu" -mthumb -mfloat-abi=soft "${flags[@]}" -c "$f" -o "$dir/${f##*/}.o"
  done
  arm-none-eabi-g++ -mcpu="$cpu" -mthumb -mfloat-abi=soft -nostdlib -r "$dir"/*.o -o "$out/$cpu.o"
  arm-none-eabi-size "$out/$cpu.o"
done
