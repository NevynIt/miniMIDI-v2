#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
export SOURCE_DATE_EPOCH=1797811200
out=build/r9/update
cmake -S bringup/update -B "$out" -G Ninja -DPICO_BOARD=pico -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build "$out" -j6
arm-none-eabi-size "$out"/{resident,link_a,link_b}.elf
python3 -B bringup/update/bootstrap.py "$out"
sha256sum "$out"/{bootstrap,link_a,link_b}.uf2
