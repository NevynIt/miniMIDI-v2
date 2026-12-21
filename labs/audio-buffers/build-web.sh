#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p build/site build/r37
em++ -std=c++20 -I src -I r37/results -O3 -UNDEBUG -fno-exceptions r37/model.cpp -o build/r37/web.js \
  -sSTACK_SIZE=524288 -sMODULARIZE=1 -sEXPORT_NAME=createR37 -sEXPORTED_FUNCTIONS=_rehearse \
  -sEXPORTED_RUNTIME_METHODS=HEAPU8 -sSINGLE_FILE=1 -sENVIRONMENT=web,node
em++ -std=c++17 -O3 -fno-exceptions src/render.cpp -o build/site/engine.js \
  -sMODULARIZE=1 -sEXPORT_NAME=createR02 -sEXPORTED_FUNCTIONS=_render \
  -sEXPORTED_RUNTIME_METHODS=HEAP16 -sSINGLE_FILE=1 -sENVIRONMENT=web,node
node tests/wasm.cjs
sh r120/wasm.sh
python3 -B host/site.py
