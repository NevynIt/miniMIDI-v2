#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
em++ -std=c++20 -O3 -fno-exceptions -fno-rtti -Iinclude -Ibuild-r159 r159/{engine,take}.cpp \
  --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sSTACK_SIZE=32768 -sINITIAL_MEMORY=131072 \
  -sEXPORTED_FUNCTIONS=_start,_render,_trace -o build-r159/take.wasm
node r159/parity.cjs
