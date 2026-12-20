#!/bin/bash
# Build only. The YD profile exposes UART0 and never configures the UART1 pins.
set -euo pipefail
cd "$(dirname "$0")/.."
export PICO_SDK_PATH="${PICO_SDK_PATH:-/opt/pico-sdk}"
bash r69/prepare.sh
for board in pico r69_2350b; do
 dir=build-r43/$board
 cmake -G Ninja -S pico -B "$dir" -DPICO_BOARD_HEADER_DIRS="$PWD/pico" \
   -DPICO_BOARD="$board" -DMM_R69=ON -DMM_WIRED_UART=ON -DMM_CDC_ONLY=ON \
   -DMM_YD_FREE_GP20_21=OFF -DCMAKE_BUILD_TYPE=Release
 cmake --build "$dir" -j6
 arm-none-eabi-size "$dir"/lua_probe.elf
done
