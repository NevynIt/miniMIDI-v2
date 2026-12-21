#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
b="$PWD/build-r70"
running() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
running
mkdir -p "$b"/{results,sanitized}
git -C ../.. diff --exit-code 3213e96081f2 -- labs/dsp-vm/{spread/spread.hpp,src/native.cpp,tools/fm_table.py,include/dsp/program.hpp}
for h in music.hpp wire.hpp; do
    git show "79af7e0:labs/audio-buffers/src/$h" > "$b/$h"
done
python3 tools/table.py "$b/sine.inc" 1 16
python3 tools/fm_table.py "$b/fm.inc"
flags=(-I"$b" -Iinclude -std=c++20 -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32
    -DDSP_NATIVE_CHAIN=1 -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -Wall -Wextra -Werror r70/replay.cpp src/native.cpp)
c++ "${flags[@]}" -O3 -o "$b/replay"
(cd "$b/results"; ../replay)
running
c++ "${flags[@]}" -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all -o "$b/check"
(cd "$b/sanitized"; ../check)
for name in score capacity swaps trace discovery; do
    cmp "$b/results/$name.csv" "$b/sanitized/$name.csv"
    if [[ ${1:-} != --generate ]]; then cmp "r70/results/$name.csv" "$b/results/$name.csv"; fi
done
python3 r70/evidence.py
