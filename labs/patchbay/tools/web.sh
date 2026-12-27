#!/bin/bash
set -eo pipefail
cd "$(dirname "$0")/.."
if ! command -v em++ >/dev/null; then source "${EMSDK:-/opt/emsdk}/emsdk_env.sh" >/dev/null; fi
mkdir -p dist build artifacts
em++ -O3 -flto -std=c++17 -fno-exceptions -fno-rtti -Iinclude src/{engine,studio,web}.cpp \
  --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sINITIAL_MEMORY=16777216 -o dist/patchbay.wasm
if [ -f ../usb-descriptors/src/command.hpp ]; then
  python3 pico/tables.py build/ferry-tables.inc
  em++ -O3 -flto -std=c++17 -fno-exceptions -fno-rtti -DPATCHBAY_FIXED16=1 \
    -Iinclude -Ipico -Ibuild -I../usb-descriptors/src src/engine.cpp pico/{ferry,browser}.cpp \
    --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sINITIAL_MEMORY=16777216 -o build/ferry.wasm
  python3 tools/ferry.py
fi
cp -R web/. dist/
mkdir -p dist/r196
cp r196/index.html dist/r196/
mkdir -p dist/r223
cp r223/index.html dist/r223/
mkdir -p dist/r226
cp r226/index.html dist/r226/
if [ -d artifacts ]; then cp -R artifacts dist/; fi
python3 tools/standalone.py
