#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/r120
"${EMXX:-/opt/emsdk/upstream/emscripten/em++}" -std=c++17 -O3 -fno-exceptions \
    r120/listen.cpp --no-entry -o build/r120/web.js \
    -sSTACK_SIZE=131072 -sMODULARIZE=1 -sEXPORT_NAME=createR120 \
    -sEXPORTED_FUNCTIONS=_r120_phrase,_r120_stem,_r120_count,_r120_listen \
    -sEXPORTED_RUNTIME_METHODS=HEAP16 -sSINGLE_FILE=1 -sENVIRONMENT=web,node
node r120/wasm.cjs
