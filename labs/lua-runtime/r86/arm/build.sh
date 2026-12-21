#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
for cpu in cortex-m0plus cortex-m33; do
  test ! -e /tmp/minimidi-watch-20261219/STOP
  dir=build-r86/$cpu
  cmake -G Ninja -S r86/arm -B "$dir" -DCPU="$cpu"
  cmake --build "$dir" --target arm-run -j4
  arm-none-eabi-size "$dir/arm-run"
done
