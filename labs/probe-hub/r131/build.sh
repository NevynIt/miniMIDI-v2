#!/usr/bin/env bash
# Offline only. No fetching, USB discovery, reset or flashing.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${PICO_SDK_PATH:?Set PICO_SDK_PATH to Pico SDK 2.1.1}"
export SOURCE_DATE_EPOCH=1797854400
for profile in base card; do
    dest="build/r131/$profile-build"
    card=OFF
    if [[ $profile == card ]]; then card=ON; fi
    cmake -S r131 -B "$dest" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DR131_CARD="$card" -DPICO_TINYUSB_PATH="$PWD/build/tinyusb-next" \
        -DPICO_PIO_USB_PATH="$PWD/build/Pico-PIO-USB"
    cmake --build "$dest" --target trace -j4
done
cmake --build build/r131/base-build --target r95 -j4
python3 -B r131/validate.py build/r131/base-build build/r131/card-build
