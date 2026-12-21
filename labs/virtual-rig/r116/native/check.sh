#!/usr/bin/env bash
# Use only the same sources prepared for the normal WASM build.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$PWD/build/r116
code=$PWD/r116/native
cd "$out/input/labs/apc-emulator"
g++ -std=c++20 -O2 -Wall -Wextra -Werror -I"$code" -Ir101 -Ibuild/r101 \
  -I../patchbay/include -I../sequencer/include -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1 \
  "$code/lamps_test.cpp" ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp \
  -o "$out/check-lamps"
"$out/check-lamps"
