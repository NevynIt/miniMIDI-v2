#!/usr/bin/env bash
# Build only. No flash or hardware access. Pico 2 is compile-only and unassigned.
set -euo pipefail
cd "$(dirname "$0")/../.."
test "$(git -c safe.directory='*' -C "${PICO_SDK_PATH:?}" rev-parse HEAD)" = bddd20f928ce76142793bef434d4f75f4af6e433
stamp=$(sha256sum experiments/r01/{CMakeLists.txt,build.sh,duplex.pio,trial.cpp,wave.hpp} experiments/transport.pio src/yd_bench.hpp | sha256sum | cut -c1-12)
export SOURCE_DATE_EPOCH=1797638400
for board in pico pico2; do
    dir=build/r01/$board
    cmake -G Ninja -B "$dir" -S experiments/r01 -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD="$board" -DR01_SOURCE="$stamp"
    cmake --build "$dir" -j8
    arm-none-eabi-size "$dir"/r01.elf
    sha256sum "$dir"/r01.uf2
    echo "$stamp" >"$dir"/source.txt
done
