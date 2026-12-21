#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=${1:?provide scratch directory}
test ! -e /tmp/minimidi-watch-20261219/STOP
test ! -L /tmp/minimidi-watch-20261219/STOP
tar -xf ../lua-runtime/vendor/lua-5.4.8.tar.gz -C "$work"
lua="$work/lua-5.4.8/src"
make -s -j2 -C "$lua" liblua.a
dsp=../dsp-vm
flags=(-std=c++20 -O2 -Wall -Wextra -I"$dsp/include" -I"$dsp/sampler" -I"$work" -I"$work/dsp"
  -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1
  -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DR12_PAGES=16)
c++ "${flags[@]}" "$dsp/sampler/freeze.cpp" "$work/dsp/libdsp.a" -o "$work/freeze"
"$work/freeze" <"$dsp/studio/ember.dsp" >"$work/ember.inc"
c++ "${flags[@]}" -I"$lua" r90/{replay,controls}.cpp "$work/dsp/libdsp.a" "$lua/liblua.a" -lm -o "$work/replay"
