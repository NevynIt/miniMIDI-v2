#!/usr/bin/env bash
# Build locally without accessing a USB device.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop" && test ! -L "$stop"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export SOURCE_DATE_EPOCH=1797724800
b="$PWD/build/r50"
cache=${PROBE_CACHE:-/workspace/labs/probe-hub/labs/probe-hub/build}
extract_usb_source() {
    local sub=$1 rev=$2
    if [[ ! -f "$b/$sub/$rev" ]]; then
        mkdir -p "$b/$sub"
        git -C "$cache/$sub" archive "$rev" | tar -xf - -C "$b/$sub"
        touch "$b/$sub/$rev"
    fi
}
extract_usb_source tinyusb-next dae3f9a366bfcddbf9dcf1b48d7500286a849539
extract_usb_source Pico-PIO-USB b186e36bea0f3bcc2ee94ca1fa81e7f71281443a
make build/profile
build/profile --midi 4 2 'miniMIDI R50' >"$b/profile.json"
python3 -c 'import json,sys; p=json.load(sys.stdin); assert not p["errors"]; print(p["header"])' <"$b/profile.json" >"$b/profile.h"
python3 pico-drive/pack.py "$b/drive_image.h" r50/start.html --label R50
cmake -S r50 -B "$b" -G Ninja -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
    -DPICO_TINYUSB_PATH="$b/tinyusb-next" -DPICO_PIO_USB_PATH="$b/Pico-PIO-USB"
cmake --build "$b" -j5
arm-none-eabi-size "$b/roles.elf"
sha256sum "$b/roles.uf2"
