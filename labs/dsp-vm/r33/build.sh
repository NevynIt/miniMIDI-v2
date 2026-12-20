#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
# Pin the SDK build date to the recorded trial for a byte-for-byte rebuild.
export SOURCE_DATE_EPOCH=1797724800
b=build-r33
mkdir -p "$b"
python3 tools/fm_table.py "$b/fm.inc"
python3 tools/table.py "$b/sine.inc" 1 16
if [[ ${1:-} != --host ]]; then
    cmake -S r33 -B "$b" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    cmake --build "$b" -j6
    arm-none-eabi-size "$b"/{rescue,ram33,fm33}.elf
fi
c++ -std=c++20 -O3 -Wall -Wextra -Werror -I"$b" -Iinclude -Ispread -I../audio-buffers/src \
    -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 \
    -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DDSP_NATIVE_CHAIN=1 \
    r33/reference.cpp src/native.cpp -o "$b/reference"
