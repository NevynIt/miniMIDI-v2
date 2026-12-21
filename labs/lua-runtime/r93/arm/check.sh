#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
for cpu in cortex-m33 cortex-m0plus; do
  test ! -e /tmp/minimidi-watch-20261219/STOP
  dir=build-r93/$cpu
  cmake -G Ninja -S r86/arm -B "$dir" -DCPU="$cpu" -DMM_R93=ON
  cmake --build "$dir" --target arm-run -j5
  arm-none-eabi-size "$dir/arm-run"
done
PYTHONPATH="build/emu:${PYTHONPATH:-}" python3 r93/arm/run.py
