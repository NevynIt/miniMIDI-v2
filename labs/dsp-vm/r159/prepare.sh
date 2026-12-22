#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
b=build-r159
mkdir -p "$b"
python3 tools/table.py "$b/sine.inc" 1 16
python3 tools/fm_table.py "$b/fm.inc"
python3 r159/extract.py
flags=(-std=c++20 -Iinclude -I"$b" -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DDSP_NATIVE_CHAIN=0)
c++ "${flags[@]}" -O1 r159/emit.cpp src/program.cpp src/native.cpp -o "$b/emit"
"$b/emit" r16/results/script.dsp r16/pair.dsp r159/shade.dsp > "$b/units.inc"
c++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude -I"$b" -c r159/engine.cpp -o "$b/engine.o"
c++ "${flags[@]}" -O2 r159/oracle.cpp src/{native,program,vm}.cpp build-r159/engine.o -o "$b/oracle"
"$b/oracle"
