#!/bin/bash
set -eo pipefail
cd "$(dirname "$0")/.."
if ! command -v em++ >/dev/null; then source "${EMSDK:-/opt/emsdk}/emsdk_env.sh" >/dev/null; fi
mkdir -p dist
em++ -O3 -flto -std=c++17 -fno-exceptions -fno-rtti -Iinclude src/{engine,studio,web}.cpp \
  --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sINITIAL_MEMORY=16777216 -o dist/patchbay.wasm
cp -R web/. dist/
if [ -d artifacts ]; then cp -R artifacts dist/; fi
python3 tools/standalone.py
