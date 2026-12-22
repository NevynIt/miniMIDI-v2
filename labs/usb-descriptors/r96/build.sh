#!/usr/bin/env bash
# Build in an ignored snapshot. Never change APC's checkout or open a USB port.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
check_stop() { test ! -e "$stop" && test ! -L "$stop"; }
check_stop
rev=7abeff13487f99edf4a90ba75ce760a6afa2f92e
b="$PWD/build/r96"
root="$b/source"
lab="$root/labs/apc-emulator"
usb="$root/labs/usb-descriptors"
live="$lab/build/live"
mkdir -p "$live" "$usb/r96"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export SOURCE_DATE_EPOCH=1797811200
# Pinned Git objects only. Override PROBE_CACHE for another offline SDK mirror.
cache=${PROBE_CACHE:-/workspace/labs/probe-hub/labs/probe-hub/build}
extract() {
  if [[ ! -f "$b/$1/$2" ]]; then
    mkdir -p "$b/$1"
    git -C "$cache/$1" archive "$2" | tar -xf - -C "$b/$1"
    touch "$b/$1/$2"
  fi
}
extract tinyusb-next dae3f9a366bfcddbf9dcf1b48d7500286a849539
extract Pico-PIO-USB b186e36bea0f3bcc2ee94ca1fa81e7f71281443a
# Re-extract the original files on every run, including after a failed patch.
git -C ../.. archive "$rev" labs/apc-emulator/{performance,web/live,web/preview.js,web/apc-key-25.js,r66/files.hpp,r68/drums.hpp} \
  labs/patchbay/{include,src/engine.cpp} labs/sequencer/{include,src} \
  labs/lua-runtime/vendor/lua-5.4.8.tar.gz labs/usb-descriptors/{pico-drive,r50/tusb_config.h,r80/weact_r80.h,src} | tar -xf - -C "$root"
cp r96/{host,pico,callbacks,midi,live}.hpp "$usb/r96"
if [[ ! -f "$live/APC-Live.html" || ! -f "$live/kit_roles.inc" ]]; then
  (cd "$lab" && bash performance/build.sh web)
fi
if [[ ! -f "$live/profile.h" ]]; then
  g++ -std=c++17 -O2 "$usb"/src/{profile,main}.cpp -o "$b/profile"
  "$b/profile" --midi 4 2 'miniMIDI APC' >"$live/profile.json"
  python3 -c 'import json,sys; p=json.load(sys.stdin); assert not p["errors"]; print(p["header"])' <"$live/profile.json" >"$live/profile.h"
fi
if [[ "$live/APC-Live.html" -nt "$live/drive_image.h" ]]; then
  python3 "$usb/pico-drive/pack.py" "$live/drive_image.h" "$live/APC-Live.html" --label APCLIVE
fi
build() {
  check_stop
  local dir="$live/$1"
  cmake -S "$lab/performance" -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DPICO_BOARD=weact_r80 -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
    -DPICO_TINYUSB_PATH="$b/tinyusb-next" -DPICO_PIO_USB_PATH="$b/Pico-PIO-USB" "${@:2}" >"$b/$1.log" 2>&1 || { tail -50 "$b/$1.log"; exit 1; }
  cmake --build "$dir" --target apc_live -j4 >>"$b/$1.log" 2>&1 || { grep -E 'error:|failed|overflowed|undefined reference' "$b/$1.log" | tail -26; exit 1; }
  echo "$1"
  (cd "$dir" && arm-none-eabi-size apc_live.elf && sha256sum apc_live.uf2)
}
if [[ ${1:-} == base ]]; then build base; exit; fi
(cd "$root" && patch --batch -s -p1 < "$b/../../r96/apc-live.patch")
build gated -DR96_HOST_POWER_CLEARED=OFF
build enabled -DR96_HOST_POWER_CLEARED=ON
