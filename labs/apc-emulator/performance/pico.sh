#!/usr/bin/env bash
# Build only. No USB enumeration, reset or deployment.
set -euo pipefail
cd "$(dirname "$0")/.."
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
b=$PWD/build/live
mkdir -p "$b" artifacts
cache=${PROBE_CACHE:-/workspace/labs/probe-hub/labs/probe-hub/build}
extract() {
  if [[ ! -e "$b/$1/$2" ]]; then
    mkdir -p "$b/$1"
    git -C "$cache/$1" archive "$2" | tar -xf - -C "$b/$1"
    touch "$b/$1/$2"
  fi
}
extract tinyusb-next dae3f9a366bfcddbf9dcf1b48d7500286a849539
extract Pico-PIO-USB b186e36bea0f3bcc2ee94ca1fa81e7f71281443a
u=../usb-descriptors
g++ -std=c++17 -O2 "$u"/src/{profile,main}.cpp -o "$b/profile"
"$b/profile" --midi 4 2 'miniMIDI APC' >"$b/profile.json"
python3 -c 'import json,sys; p=json.load(sys.stdin); assert not p["errors"]; print(p["header"])' <"$b/profile.json" >"$b/profile.h"
python3 "$u"/pico-drive/pack.py "$b/drive_image.h" "$b/APC-Live.html" --label APCLIVE
for board in weact_r80 pico2 pico; do
  cmake -S performance -B "$b/$board" -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD="$board" -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
    -DPICO_TINYUSB_PATH="$b/tinyusb-next" -DPICO_PIO_USB_PATH="$b/Pico-PIO-USB" >"$b/$board.config" 2>&1 || { tail -30 "$b/$board.config"; exit 1; }
  cmake --build "$b/$board" -j5 >"$b/$board.log" 2>&1 || { grep -E 'error:|failed|overflowed|undefined reference' "$b/$board.log" |head -15; exit 1; }
  arm-none-eabi-size "$b/$board/apc_live.elf"
  cp "$b/$board/apc_live.uf2" "artifacts/APC-Live-$board.uf2"
done
