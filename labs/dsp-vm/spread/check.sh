#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-r22
python3 tools/table.py build-r22/sine.inc 1 16
python3 tools/fm_table.py build-r22/fm.inc
flags=(-Ibuild-r22 -Iinclude -I../audio-buffers/src -std=c++20 -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1 -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1)
c++ "${flags[@]}" -Wall -Wextra -Werror -O3 spread/test.cpp src/native.cpp -o build-r22/spread
build-r22/spread | tee build-r22/expected.txt
c++ "${flags[@]}" -DR22_GENERIC=1 -O3 spread/test.cpp src/native.cpp -o build-r22/generic
build-r22/generic | cmp build-r22/expected.txt -
c++ "${flags[@]}" -no-pie -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all spread/test.cpp src/native.cpp -o build-r22/sanitize
build-r22/sanitize | cmp build-r22/expected.txt -
python3 spread/evidence.py
