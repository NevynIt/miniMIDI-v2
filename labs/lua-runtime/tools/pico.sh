#!/usr/bin/env bash
# Build only. This script never opens a device, launches a USB tool or flashes.
set -eu
export PICO_SDK_PATH="${PICO_SDK_PATH:-/opt/pico-sdk}"
for mode in OFF ON; do
  dir=build-pico
  if [ "$mode" = OFF ]; then dir=build-pico-off; fi
  cmake -S pico -B "$dir" -G Ninja -DPICO_BOARD=pico -DMM_LUA="$mode" -DCMAKE_BUILD_TYPE=Release
  cmake --build "$dir" -j 6
done
arm-none-eabi-size build-pico{,-off}/lua_probe.elf
