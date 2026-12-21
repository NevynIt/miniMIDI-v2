#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
running() { [[ ! -e $stop && ! -L $stop ]] || exit 97; }
running
b="$PWD/build/r94"
d=../dsp-vm
if [[ ${1:-} != fast || ! -f "$b/assets.hpp" ]]; then bash r94/prepare.sh; fi
running
flags=(-std=c++20 -ffp-contract=off -I"$b" -I"$b/dsp" -I"$d/include" -I"$d/sampler"
  -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1
  -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DR12_PAGES=16 -fno-exceptions -fno-rtti
  -fno-threadsafe-statics -ffunction-sections -fdata-sections)
units=(r94/engine.cpp "$b/labs/mmedia/r90/controls.cpp" "$d/src/native.cpp")
c++ "${flags[@]}" -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -no-pie \
  -Wl,--gc-sections "${units[@]}" r94/native.cpp -o "$b/native"
running
${EMXX:-/opt/emsdk/upstream/emscripten/em++} "${flags[@]}" -Oz --no-entry -sSTANDALONE_WASM=1 \
  -sFILESYSTEM=0 -sSTACK_SIZE=65536 -sINITIAL_MEMORY=4194304 \
  -sEXPORTED_FUNCTIONS=_startReed,_perform,_readback,_renderReed,_led "${units[@]}" -o "$b/engine.wasm"
running
install -m 644 "$b/engine.wasm" web/r94/engine.wasm
