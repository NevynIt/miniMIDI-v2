#!/usr/bin/env bash
# Link check against the same Studio reference as R64. No USB, UF2 or flashing.
set -euo pipefail
cd "$(dirname "$0")"
b="$PWD/../build-r87"
u="$b/full/labs/usb-descriptors"
check_request() {
    test ! -e /tmp/minimidi-watch-20261219/STOP
    test ! -L /tmp/minimidi-watch-20261219/STOP
}
check_request
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
mkdir -p "$b"/{full,results}
build_image() {
    local board dir
    for board in pico2 pico; do
        check_request
        dir="$u/build/$board"
        cmake -G Ninja -S "$u/firmware" -B "$dir" -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release \
            -DMM_ENGINE="$u/studio" -DMM_DUET=ON -DMM_ENSEMBLE=ON -DMM_STUDIO=ON \
            -DPICO_NO_PICOTOOL=1 -DFETCHCONTENT_FULLY_DISCONNECTED=ON >> "$b/$1.log" 2>&1
        cmake --build "$dir" --target mm_usb.elf --parallel 4 >> "$b/$1.log" 2>&1
        arm-none-eabi-size "$dir"/mm_usb.elf
        arm-none-eabi-nm -n -S "$dir"/mm_usb.elf > "$b/$board-$1.nm"
        cp "$dir/mm_usb.elf.map" "$b/$board-$1.map"
    done
}
if [[ ${1:-} != --relink ]]; then
    git -C ../../.. archive 68a258cb8d291e708386e02ea72895a77140dd26 LICENSE labs/usb-descriptors | tar xm -C "$b/full"
    make -C "$u" studio-pack > "$b/pack.log" 2>&1
    build_image base
    if [[ ${1:-} == --base ]]; then exit; fi
fi
check_request
python3 -B overlay.py
build_image first
check_request
make -C "$u" test-studio > "$b/test-studio.log" 2>&1
grep 'Studio passed' "$b/test-studio.log"
python3 -B spans.py
