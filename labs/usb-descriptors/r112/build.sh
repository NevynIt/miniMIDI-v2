#!/usr/bin/env bash
# Build only. No USB, SWD, serial access or downloads.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
check_stop() { test ! -e "$stop" && test ! -L "$stop"; }
check_stop
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export SOURCE_DATE_EPOCH=1797811200
b="$PWD/build/r112"
mkdir -p "$b"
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
git show 64061fdd9210:labs/apc-emulator/artifacts/APC-Live-R105-weact_r80.uf2 > "$b/r105.uf2"
git show fc39c392808d:labs/probe-hub/bringup/r9_weact.h > "$b/r9_weact.h"
git show fc39c392808d:labs/probe-hub/r95/usb.hpp | sed '/^\/\/ No downstream/,$d;s/miniMIDI R95/miniMIDI R112/' > "$b/cdc.hpp"
git show fc39c392808d:labs/probe-hub/r131/handoff.json > "$b/rig.json"
python3 - "$b" <<'PY'
import json,sys
from pathlib import Path
b=Path(sys.argv[1])
r=json.loads((b/'rig.json').read_text())
m=next(t for t in r.values() if type(t)==dict and 'A' in t and 'B' in t)
(b/'ids.hpp').write_text(''.join(f'constexpr char {name}ID[]="{m[k]["uid"]}";\n' for k,name in zip('AB',['alpha','bravo'])))
PY
if [[ ! -e "$b/source/PIN" ]]; then
    root=$(git rev-parse --show-toplevel)
    mkdir -p "$b/source"
    git -C "$root" archive 64061fdd9210 labs/apc-emulator/{r101,r105,r66,r68,performance} labs/lua-runtime/vendor/lua-5.4.8.tar.gz labs/patchbay/{include,src} labs/sequencer/{include,src} | tar -xf - -C "$b/source"
    git -C "$root" archive f11c27b5858d labs/object-store/{r103/preload.hpp,usb-bank/pack.py} | tar -xf - -C "$b/source"
    git -C "$root" archive afd6c8664313 labs/mmedia/r98/{mmb1.hpp,stage} | tar -xf - -C "$b/source"
    (cd "$b/source/labs/apc-emulator" && bash r101/build.sh prepare)
    python3 "$b/source/labs/object-store/usb-bank/pack.py" "$b" "$PICO_SDK_PATH" >"$b/parts.txt"
    touch "$b/source/PIN"
fi
check_stop
python3 r112/prepare.py "$b"
mode=${1:-base}
pio="$b/Pico-PIO-USB"
case "$mode" in
  base) ;;
  off|on)
    pin=399479837efcc835a807a9d25c0e86a5b93ef5b8
    tar="$b/vendor/$pin.tgz"
    mkdir -p "$b/vendor"
    if [[ ! -e "$tar" ]]; then
        curl -fsSL "https://codeload.github.com/adafruit/Pico-PIO-USB/tar.gz/$pin" -o "$tar"
    fi
    echo "69564cf94b9b6e4705e9f996a1a9603fa4dbdd36f69ed94a896d0b127eeda14e  $tar" | sha256sum -c
    pio="$b/adafruit"
    if [[ ! -e "$pio/src/pio_usb.c" ]]; then
        mkdir -p "$pio"
        tar -xzf "$tar" -C "$pio" --strip-components=1
    fi ;;
  *) exit 2 ;;
esac
python3 r112/adapt.py "$pio"
for role in alpha; do
    check_stop
    dir="$b/$mode/$role"
    log="$b/$mode.log"
    (cmake -S r112 -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCACHE112="$b" -DMODE="$mode" \
      -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DPICO_TINYUSB_PATH="$b/tinyusb-next" -DPICO_PIO_USB_PATH="$pio" &&
      cmake --build "$dir" --target "$role" -j5) > "$log" 2>&1 || {
        grep -E 'error:|failed|overflowed|undefined reference|Error' "$log" | tail -18; exit 1; }
    arm-none-eabi-size "$dir/$role.elf"
    arm-none-eabi-nm "$dir/$role.elf" > "$dir/$role.syms"
    ! grep -Eq ' (tuh_(audio|hid|cdc)_|spi_init|i2s_|tuh_msc_write10|disk_write)' "$dir/$role.syms" || exit 1
    (cd "$dir" && sha256sum "$role.uf2")
done
