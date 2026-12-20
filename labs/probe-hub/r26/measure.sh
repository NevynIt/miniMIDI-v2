#!/usr/bin/env bash
# Run after build.sh. Keep raw times in build, outside the source tree.
set -euo pipefail
cd "$(dirname "$0")/.."
b=build/r26
for target in cortex-m33 cortex-m0plus; do
    arm-none-eabi-g++ -mcpu="$target" -mthumb -mfloat-abi=soft -ffunction-sections \
      -std=c++20 -ffreestanding -fno-exceptions -fno-rtti -Os -I"$b" -c r26/footprint.cpp -o "$b/$target.o"
    arm-none-eabi-nm -S --radix=d "$b/$target.o" |grep -E ' (synthetic|full|reduced)$'
done
"$b/time" > "$b/native.txt"
node r26/time.cjs > "$b/wasm.txt"
python3 r26/report.py > "$b/times.json"
cat "$b/times.json"
