#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Werror -O2 test.cpp -o build/test
build/test
python3 -B setup.py
for board in pico r9_weact; do
  cmake -S . -B build/$board -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=$board
  cmake --build build/$board -j6
  arm-none-eabi-size build/$board/halo.elf
  sha256sum build/$board/halo.uf2
done
../../probe-hub/bringup/delta check build/pico/halo.uf2
