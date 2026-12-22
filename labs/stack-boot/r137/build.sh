#!/bin/bash
set -euo pipefail
export SOURCE_DATE_EPOCH=1797897600
cd "$(dirname "$0")"
mkdir -p build
python3 -B prepare.py
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=pico
cmake --build build -j4
arm-none-eabi-size build/card137.elf
sha256sum build/card137.uf2
