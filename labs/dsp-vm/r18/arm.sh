#!/usr/bin/env bash
# Build the Studio ELF only. Never transfer it, generate a flash command or use USB.
set -euo pipefail
cd "$(dirname "$0")/.."
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
work="$PWD/build-r18"
cd "$work/full/labs/usb-descriptors"
for board in pico2 pico; do
  test ! -e /tmp/minimidi-watch-20261219/STOP
  test ! -L /tmp/minimidi-watch-20261219/STOP
  bin=build/${board}
  cmake -G Ninja -S firmware -B "$bin" -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release \
     -DMM_ENGINE="$PWD/studio" -DMM_DUET=ON -DMM_ENSEMBLE=ON -DMM_STUDIO=ON \
     -DPICO_NO_PICOTOOL=1 -DFETCHCONTENT_FULLY_DISCONNECTED=ON
  cmake --build "$bin" --target mm_usb.elf --parallel 4
  arm-none-eabi-size "$bin"/mm_usb.elf
  arm-none-eabi-size -A "$bin"/mm_usb.elf > "$work/$1-$board.size"
  arm-none-eabi-nm -n "$bin"/mm_usb.elf > "$work/$1-$board.nm"
done
