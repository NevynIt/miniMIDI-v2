#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk} SOURCE_DATE_EPOCH=1797811200
for role in A C; do
    board=pico
    if [[ $role == A ]]; then board=r9_weact; fi
    dir="${1:-/tmp/h28}/$role"
    cmake -G Ninja -B "$dir" -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release
    cmake --build "$dir" -j6
    arm-none-eabi-size "$dir/h28.elf"
    arm-none-eabi-readelf -l "$dir/h28.elf"
    sha256sum "$dir/h28.elf"
done
