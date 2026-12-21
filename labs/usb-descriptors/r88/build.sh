#!/usr/bin/env bash
# No device access or network fetches. Stock and opt-in profiles share flags.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
check_request() { if [[ -e "$stop" || -L "$stop" ]]; then echo STOP; exit 1; fi; }
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export SOURCE_DATE_EPOCH=1797724800
b=build/r88
mkdir -p "$b"
check_request
if [[ -z "${R88_FAST:-}" ]]; then make studio-pack; fi
if [[ "${1:-}" != stock ]]; then
    git show 7ce0ac1a04eec6af647d3fa963d965cea8645b68:labs/dsp-vm/r64/starter.hpp > "$b/starter.hpp"
    python3 r88/prepare.py
fi
profiles=("$@")
if (( ! $# )); then profiles=(stock guard solo both); fi
for mode in "${profiles[@]}"; do
    for board in ${BOARDS:-pico pico2}; do
        check_request
        out="$b/$mode-$board"
        opts=()
        if [[ $mode == solo ]]; then src=r88
        else
          src=firmware
          opts=(-DMM_ENGINE="$PWD/studio" -DMM_DUET=ON -DMM_ENSEMBLE=ON -DMM_STUDIO=ON)
          if [[ $mode != stock ]]; then opts+=("-DR88=$mode"); fi
        fi
        cmake -G Ninja -S "$src" -B "$out" -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release \
            -DFETCHCONTENT_FULLY_DISCONNECTED=ON "${opts[@]}"
        check_request
        cmake --build "$out" --parallel 6
        arm-none-eabi-size "$out/mm_usb.elf"
        test "$(stat -c %s "$out/mm_usb.bin")" -le 2031616
    done
done
check_request
