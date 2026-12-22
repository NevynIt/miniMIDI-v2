#!/bin/bash
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
out=${OUT:-"$src/build"}
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
cmake -S "$src" -B "$out/pico" -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel -DPICO_BOARD=pico
cmake --build "$out/pico" --target hat162 -j4
arm-none-eabi-size "$out/pico/CMakeFiles/hat162.dir/adapter.cpp.o"
arm-none-eabi-ar rcs "$out/pico/libhat162-core.a" "$out/pico/CMakeFiles/hat162.dir/adapter.cpp.o"
