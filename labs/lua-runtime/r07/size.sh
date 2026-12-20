#!/bin/bash
# Static object sizes only. No linking, device, or clock setup.
set -eu
cd "$(dirname "$0")/.."
for cpu in cortex-m33 cortex-m0plus; do
  obj=build-r07/$cpu.o
  arm-none-eabi-g++ -Os -mcpu="$cpu" -mthumb -mfloat-abi=soft -std=c++20 \
    -DPATCHBAY_FIXED16=1 -Ibuild-r07/{score,patch}/include -c r07/size.cpp -o "$obj"
  echo "$cpu"
  arm-none-eabi-nm -S --radix=d "$obj" | grep ' B '
done
