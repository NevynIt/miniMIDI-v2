#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk} SOURCE_DATE_EPOCH=1797811200
out=${1:-/tmp/minimidi-designer}
web=../../labs/apc-emulator/web/standard/designer
for board in pico pico2; do
    dir="$out/$board"
    cmake -G Ninja -B "$dir" -DPICO_BOARD="$board" -DMM_RAM=OFF -DMM_DESIGNER=ON -DCMAKE_BUILD_TYPE=Release
    cmake --build "$dir" -j6
    arm-none-eabi-size "$dir/receiver.elf"
    test "$(stat -c %s "$dir/receiver.bin")" -le 65536
    arm-none-eabi-nm "$dir/receiver.elf" | grep -E ' __bss_end__| __StackTop| __StackBottom'
    install -m644 "$dir/receiver.uf2" "$web/$board.uf2"
done
