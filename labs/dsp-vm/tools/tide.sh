#!/usr/bin/env bash
# Build the same Fixed16 firmware adapter for browser playback.
set -eu
cd "$(dirname "$0")/.."
if ! command -v emcmake >/dev/null; then source "${EMSDK:-/opt/emsdk}/emsdk_env.sh"; fi
stage=build-tide-web
cmake -S . -B build-FIXED16 -G Ninja -DCMAKE_BUILD_TYPE=Release -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32
cmake --build build-FIXED16 --target cli --parallel 6
python3 pico/usb/demo.py --tide --web
emcmake cmake -S . -B "$stage/core" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DDSP_CORE_ONLY=ON -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32
cmake --build "$stage/core" --target dsp --parallel 6
em++ -O3 -std=c++20 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_CORE_ONLY=1 \
  -DDSP_NATIVE_CHAIN=1 -DDSP_TIDE=1 -Iinclude -I"$stage/core" -I"$stage/src" -I"$stage/build" \
  pico/usb/engine.cpp pico/usb/tide_web.cpp "$stage/core/libdsp.a" \
  --no-entry -sSTANDALONE_WASM=1 -sFILESYSTEM=0 -sSTACK_SIZE=524288 -sINITIAL_MEMORY=8388608 -o "$stage/tide.wasm"
