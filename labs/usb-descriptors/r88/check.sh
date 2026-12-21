#!/usr/bin/env bash
# Pure host checks. The DCD is a model. No host audio device or USB client.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
check_request() { if [[ -e "$stop" || -L "$stop" ]]; then echo STOP; exit 1; fi; }
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
em=${EMCMAKE:-/opt/emsdk/upstream/emscripten/emcmake}
b=build/r88
check_request
cmake -G Ninja -S r88/sim -B "$b/native" -DCMAKE_BUILD_TYPE=Release
cmake --build "$b/native" --target model enumerate -j6
check_request
"$em" cmake -G Ninja -S r88/sim -B "$b/wasm" -DCMAKE_BUILD_TYPE=Release
cmake --build "$b/wasm" --target model -j6
check_request
cmake -G Ninja -S studio/sim -B build/r08 -DCMAKE_BUILD_TYPE=Release
cmake --build build/r08 --target pico -j6
{
    "$b/native/model" "$b/test.s16"
    node r88/sim/compare.cjs
    check_request
    "$b/native/enumerate" studio "$b/both-pico/mm_usb_drive/drive_image.img"
    "$b/native/enumerate" solo "$b/solo-pico/mm_usb_drive/drive_image.img"
    "$b/native/enumerate" studio "$b/both-pico2/mm_usb_drive/drive_image.img"
    echo "Fresh Studio instance after return, Glass Tide 750 blocks, detach, 750 blocks"
    result=$(printf 'show 1\nrun 750\ndetach\nrun 750\n'|build/r08/pico)
    echo "$result"
    test "$result" = $'OK\n[3043606315,47995,47995]\nOK\n[1504252875,47992,47992]'
    check_request
    python3 r88/report.py
} | tee r88/results/offline.txt
check_request
for board in pico pico2; do
    cp "$b/both-$board/mm_usb.uf2" "artifacts/miniMIDI-Studio-Solo-$board.uf2"
done
