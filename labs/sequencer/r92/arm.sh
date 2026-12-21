#!/usr/bin/env bash
# Link only. The generated ELF is an offline size and ABI check.
set -euo pipefail
cd "$(dirname "$0")/.."
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
for board in pico2 pico; do
  test ! -e /tmp/minimidi-watch-20261219/STOP && test ! -L /tmp/minimidi-watch-20261219/STOP || exit 97
  d=build/r92/$board
  cmake -G Ninja -S r92 -B "$d" -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release \
    -DPICO_NO_PICOTOOL=1 -DFETCHCONTENT_FULLY_DISCONNECTED=ON
  cmake --build "$d" --parallel 3
  elf=$d/memory.elf
  arm-none-eabi-size "$elf"
  arm-none-eabi-nm --radix=d --print-size --demangle "$elf" | grep -E ' [BD] relay::(rig|memory|kept|receiver)$'
  arm-none-eabi-readelf -A "$elf" | grep -E 'Tag_CPU_name|Tag_CPU_arch:'
done
