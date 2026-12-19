#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p build/site
em++ -std=c++17 -O3 -fno-exceptions src/render.cpp -o build/site/engine.js \
  -sMODULARIZE=1 -sEXPORT_NAME=createR02 -sEXPORTED_FUNCTIONS=_render \
  -sEXPORTED_RUNTIME_METHODS=HEAP16 -sSINGLE_FILE=1 -sENVIRONMENT=web,node
node tests/wasm.cjs
python3 host/site.py
