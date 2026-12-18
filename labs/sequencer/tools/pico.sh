#!/usr/bin/env bash
set -euo pipefail
export PICO_SDK_PATH="${PICO_SDK_PATH:-/opt/pico-sdk}"
mkdir -p artifacts
python3 tools/sound.py
python3 tools/board.py
for board in pico pico2; do
  dir=build-$board
  target=pico-rp2040
  if [[ $board == pico2 ]]; then target=pico2-rp2350; fi
  cmake -S pico -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD="$board"
  cmake --build "$dir" --parallel 8
  arm-none-eabi-size "$dir/sequencer.elf"
  picotool info -a "$dir/sequencer.uf2"
  python3 ../usb-descriptors/pico-drive/check.py "$dir/sequencer_drive/drive_image.img" "$dir/extracted"
  cmp build/START.HTM "$dir/extracted/START.HTM"
  cp "$dir/sequencer.uf2" "artifacts/sequencer-$target.uf2"
done
python3 tools/check_uf2.py
