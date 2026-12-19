#!/usr/bin/env bash
set -eo pipefail
cd "$(dirname "$0")/.."
B="$PWD/build-sampler"
cmake -S . -B "$B/host" -G Ninja -DCMAKE_BUILD_TYPE=Release -DDSP_CORE_ONLY=ON -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32
cmake --build "$B/host" --target dsp -j6
flags=(-Iinclude -I"$B" -I"$B/host" -std=c++20 -O3 -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1 -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1)
c++ "${flags[@]}" sampler/freeze.cpp "$B/host/libdsp.a" -o "$B/freeze"
"$B/freeze" <studio/ember.dsp >"$B/ember.inc"
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh; fi
em++ "${flags[@]}" -fno-exceptions -fno-rtti -sSTANDALONE_WASM=1 -sFILESYSTEM=0 --no-entry -sSTACK_SIZE=65536 -sINITIAL_MEMORY=4194304 sampler/wasm.cpp src/native.cpp -o "$B/player.wasm"
if [[ $# -ge 1 ]]; then
    python3 -c 'import base64,sys; print("// Generated from DSP-VM sampler/build.sh\nexport default "+repr(base64.b64encode(open(sys.argv[1],"rb").read()).decode())+";")' "$B/player.wasm" >"$1/src/sampler-wasm.js"
fi
