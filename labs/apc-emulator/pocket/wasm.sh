#!/bin/bash
set -eo pipefail
source "$(dirname "$0")/env.sh"
mkdir -p out
cd "$BASE"
"${EMXX:-/opt/emsdk/upstream/emscripten/em++}" -std=c++20 -O3 -I"$ROOT/.." -I. -Ibuild/r101 -I../patchbay/include -I../sequencer/include \
  -DAPC_LIVE_SAMPLES=1 -DAPC_R105=1 -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti \
  --no-entry -sSTANDALONE_WASM -sSTACK_SIZE=524288 \
  "$ROOT/app/web.cpp" ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp -o "$ROOT/out/pocket.wasm"
