#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export SOURCE_DATE_EPOCH=1797724800
b=build-r16
mkdir -p "$b/dsp"
flags=(-std=c++20 -I"$b" -Ir16 -Iinclude -Iinclude/dsp -I../audio-buffers/src
    -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32
    -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DDSP_NATIVE_CHAIN=1)
python3 tools/fm_table.py "$b/fm.inc"
python3 tools/table.py "$b/sine.inc" 1 16
c++ "${flags[@]}" -O1 r16/assemble.cpp src/program.cpp src/native.cpp -o "$b/assemble"
"$b/assemble" > "$b/programs.inc"
python3 r16/prepare.py
c++ "${flags[@]}" -O3 -Ispread "$b/reference.cpp" src/native.cpp -o "$b/reference"
c++ "${flags[@]}" -O3 -Wall -Wextra -Werror r16/host.cpp r16/engine.cpp r16/fused.cpp "$b/vm.cpp" src/program.cpp -o "$b/host"
if [[ ${1:-} != --host ]]; then
    cmake -S r16 -B "$b" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    cmake --build "$b" -j6
    python3 r16/images.py
fi
