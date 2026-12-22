#!/bin/bash
set -eu
dest=$(cd "$(dirname "$0")" && pwd)
cd "${APC:-/workspace/labs/apc-emulator/labs/apc-emulator}"
"${CXX:-g++}" "$@" -std=c++20 -O3 -I. -Ibuild/r101 -I../patchbay/include -I../sequencer/include -DAPC_LIVE_SAMPLES=1 -DAPC_R105=1 -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti "$dest/engine.cpp" ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp -o "${TARGET:-$dest/engine}"
