#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ ${1:-} != fast ]]; then bash r135/prepare.sh; fi
"${EMXX:-/opt/emsdk/upstream/emscripten/em++}" -std=c++20 -O3 -Ibuild/r101 -Ibuild/r135 -I../patchbay/include -I../sequencer/include \
  -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1 -DAPC_R105=1 -DAPC_R135=1 -fno-exceptions -fno-rtti \
  r135/wasm.cpp ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp \
  --no-entry -sMODULARIZE=1 -sEXPORT_NAME=LibraryPlayer -sSINGLE_FILE=1 -sFILESYSTEM=0 -sENVIRONMENT=web,node \
  -sSTACK_SIZE=393216 -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAP16,HEAPU8 -o build/r135/library.js
cp build/r135/library.js web/r135/library.js
