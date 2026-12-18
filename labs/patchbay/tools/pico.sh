#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${PICO_SDK_PATH:?Set PICO_SDK_PATH to a Pico SDK checkout}"
mkdir -p artifacts
for board in pico pico2; do
  dir="build-ferry-$board"
  cmake -S pico -B "$dir" -G Ninja -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release
  cmake --build "$dir" --parallel 4
  file="$dir/night_ferry.uf2"
  arm-none-eabi-size "$dir/night_ferry.elf"
  picotool info -a "$file"
  python3 tools/check-uf2.py "$dir" "$board"
  python3 ../usb-descriptors/pico-drive/check.py "$dir/night_ferry_drive/drive_image.img" "$dir/disk"
  cmp pico/start.html "$dir/disk/START.HTM"
done
cp build-ferry-pico/night_ferry.uf2 artifacts/patchbay-pico-rp2040.uf2
cp build-ferry-pico2/night_ferry.uf2 artifacts/patchbay-pico2-rp2350.uf2
