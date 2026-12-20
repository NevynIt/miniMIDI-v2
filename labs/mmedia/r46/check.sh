#!/usr/bin/env bash
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
seq=../sequencer
c++ -std=c++17 -O2 -Wall -Wextra -I"$seq" -I"$seq/include" r46/score.cpp \
  "$seq"/src/{editor,player,record,transport}.cpp -o "$work/score"
(cd "$work" && ./score >events.json)
cmp "$work/song.sqc" r46/song.sqc
cmp "$work/events.json" r46/events.json
echo "SQC1 · native sequencer wrote and reloaded the checked score and event trace"
tar -xf ../lua-runtime/vendor/lua-5.4.8.tar.gz -C "$work"
make -s -j2 -C "$work/lua-5.4.8/src" lua
node r46/refresh.mjs
# Build only host code. Keep sibling worktrees and the installed firmware untouched.
dsp=../dsp-vm
cmake -S "$dsp" -B "$work/dsp" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DDSP_CORE_ONLY=ON -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 >/dev/null
cmake --build "$work/dsp" --target dsp -j2
flags=(-std=c++20 -O2 -I"$dsp/include" -I"$dsp/sampler" -I"$work" -I"$work/dsp"
  -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1
  -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DR12_PAGES=56)
c++ "${flags[@]}" "$dsp/sampler/freeze.cpp" "$work/dsp/libdsp.a" -o "$work/freeze"
"$work/freeze" <"$dsp/studio/ember.dsp" >"$work/ember.inc"
c++ "${flags[@]}" -I"$seq" -I"$seq/include" r46/replay.cpp \
  "$seq"/src/{editor,player,record,transport}.cpp "$work/dsp/libdsp.a" -o "$work/replay"
node r46/check.mjs "$work/lua-5.4.8/src/lua" "$work/replay"
echo "Native R04 → R12 with Ember matched WASM on all 737280 stereo frames"
echo "Lua 5.4.8 · finite setup matched the manifest in all three directories"
