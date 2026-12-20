#!/usr/bin/env bash
# Build the RAM image only. No device discovery or deployment.
set -euo pipefail
cd "$(dirname "$0")/.."
stop() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
stop
b=build-r36
if [[ ${R36_PINNED:-0} == 1 ]]; then b=build-r36-pinned; fi
mkdir -p "$b"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export SOURCE_DATE_EPOCH=1797724800
if [[ ${1:-} != --fast ]];then
    bash r35/build.sh
    cmp r35/results/demo.hex build-r35/results/demo.hex
fi
python3 -B r36/link.py prepare
stop
c++ -std=gnu++20 -O3 -I"$b" -Ibuild-r35 -Iinclude -Iinclude/dsp -I../audio-buffers/src \
    -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 \
    -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DDSP_NATIVE_CHAIN=1 \
    r36/reference.cpp src/native.cpp -o "$b/reference"
"$b/reference" 30 0 | cmp - build-r35/solo.pcm
cmake -S r36 -B "$b" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DR36_PINNED="${R36_PINNED:-0}" -DFETCHCONTENT_FULLY_DISCONNECTED=ON
cmake --build "$b" --target trial -j4
stop
python3 -B r36/link.py rebind
cmake --build "$b" --target trial -j4
python3 -B r36/link.py verify
arm-none-eabi-size "$b/trial.elf"
sha256sum "$b/trial.uf2"
