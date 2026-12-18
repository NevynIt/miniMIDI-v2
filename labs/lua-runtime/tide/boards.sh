#!/bin/bash
set -eu
export PICO_SDK_PATH="${PICO_SDK_PATH:-/opt/pico-sdk}"
mkdir -p build-tide
python3 tide/page.py
cat tide/usb/NOTICES.txt tide/drive/LICENSE tide/duet/LICENSE tide/duet/vm/NOTICE.md vendor/LUA-LICENSE.txt >build-tide/NOTICE.TXT
for board in pico pico2; do
  dir=build-tide-$board
  cmake -G Ninja -S tide -B "$dir" -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD="$board"
  cmake --build "$dir" -j6
  arm-none-eabi-size "$dir/mm_usb.elf"
  python3 tide/drive/check.py "$dir/mm_usb_drive/drive_image.img" "$dir/extracted"
  cmp ensemble/show.lua "$dir/extracted/SHOW.LUA"
  cp "$dir/mm_usb.uf2" "build-tide/Tide-$board.uf2"
done
