#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${PICO_SDK_PATH:?Set PICO_SDK_PATH to Pico SDK 2.1.1}"
case "${1:-}" in
    pico|pico2) board=$1; bench=OFF;;
    bench) board=pico; bench=ON;;
    *) echo "usage: $0 pico|pico2|bench" >&2; exit 2;;
esac
d=build/$1
cmake -G Ninja -B "$d" -S firmware -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD="$board" -DR02_BENCH="$bench"
cmake --build "$d" -j6
arm-none-eabi-size "$d/r02.elf"
if [ "$bench" = OFF ]; then
    cp "$d/r02.uf2" "artifacts/switchback-$board.uf2"
fi
