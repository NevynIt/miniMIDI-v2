#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r101/build.sh prepare
mkdir -p web/r101
"${EMXX:-/opt/emsdk/upstream/emscripten/em++}" -std=c++20 -O3 -Ibuild/r101 -I../patchbay/include -I../sequencer/include \
  -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti \
  r101/wasm.cpp ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp \
  --no-entry -sMODULARIZE=1 -sEXPORT_NAME=R101Player -sSINGLE_FILE=1 -sFILESYSTEM=0 -sENVIRONMENT=web,node \
  -sSTACK_SIZE=393216 -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAP16 -o build/r101/alpha.js
cp build/r101/alpha.js web/r101/alpha.js
