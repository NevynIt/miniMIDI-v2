#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${PICO_SDK_PATH:?Set PICO_SDK_PATH to a Pico SDK checkout}"
mkdir -p artifacts
for board in pico pico2; do
  chip=rp2040
  if [[ $board == pico2 ]]; then chip=rp2350; fi
  cmake -S pico -B "build-$board" -G Ninja -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release
  cmake --build "build-$board" --parallel 4
  output="artifacts/patchbay-$board-$chip.uf2"
  cp "build-$board/patchbay_probe.uf2" "$output"
  arm-none-eabi-size "build-$board/patchbay_probe.elf"
  picotool info -a "$output"
done
