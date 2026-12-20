#!/usr/bin/env bash
# Offline only. No device discovery or flashing.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
check_request() { if [[ -e "$stop" || -L "$stop" ]]; then echo STOP; exit 1; fi; }
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export SOURCE_DATE_EPOCH=1797724800
check_request
mkdir -p build/r80
make studio-pack
for slot in a b; do
    check_request
    offset=0x10000
    if [[ $slot == b ]]; then offset=0x210000; fi
    dir=build/r80/$slot
    cmake -G Ninja -S firmware -B "$dir" -DPICO_BOARD_HEADER_DIRS="$PWD/r80" -DPICO_BOARD=weact_r80 \
      -DCMAKE_BUILD_TYPE=Release -DMM_ENGINE="$PWD/studio" -DMM_DUET=ON -DMM_ENSEMBLE=ON -DMM_STUDIO=ON \
      -DR80_OFFSET="$offset" -DFETCHCONTENT_FULLY_DISCONNECTED=ON
    cmake --build "$dir" --parallel 6
    arm-none-eabi-size "$dir"/{selector,mm_usb}.elf
done
check_request
python3 r80/pack.py
python3 r80/bundle.py
