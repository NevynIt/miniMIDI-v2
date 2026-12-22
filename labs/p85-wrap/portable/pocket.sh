#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [ ! -f out/pocket/app/session.hpp ]; then
    mkdir -p out/pocket
    git -C ../../.. archive 551788eb6a15abade4d79f2d77cad2c9a341b5d3:labs/apc-emulator/pocket engine app/session.hpp | tar -x -C out/pocket
fi
root=$PWD
cd out/pocket/engine/labs/apc-emulator
"${CXX:-g++}" -std=c++20 -O3 -Wno-return-type -I"$root/out/pocket" -I. -Ibuild/r101 -I../patchbay/include -I../sequencer/include \
  -DAPC_LIVE_SAMPLES=1 -DAPC_R105=1 -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti \
  "$root/pocket.cpp" ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp -o "$root/out/pocket-render"
cd "$root"
out/pocket-render <out/performance.txt >out/native.pcm
node pcm.cjs
