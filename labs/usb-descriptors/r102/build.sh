#!/usr/bin/env bash
# Build only. No USB, SWD, serial access or downloads.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
check_stop() { test ! -e "$stop" && test ! -L "$stop"; }
check_stop
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export SOURCE_DATE_EPOCH=1797811200
b="$PWD/build/r102"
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
git show fc39c392808d:labs/probe-hub/r95/usb.hpp | sed '/^\/\/ No downstream/,$d;s/miniMIDI R95/miniMIDI R102/' > "$b/cdc.hpp"
git show fc39c392808d:labs/probe-hub/r131/handoff.json > "$b/rig.json"
python3 - "$b" <<'PY'
import json,sys
from pathlib import Path
b=Path(sys.argv[1])
r=json.loads((b/'rig.json').read_text())
m=next(t for t in r.values() if type(t)==dict and 'A' in t and 'B' in t)
(b/'ids.hpp').write_text(''.join(f'constexpr char {name}ID[]="{m[k]["uid"]}";\n' for k,name in zip('AB',['alpha','bravo'])))
f=b/'Pico-PIO-USB/src/pio_usb_host.c'
s=f.read_text()
if 'r102_frame_done' not in s:
    assert s.count('  pio_usb_host_frame();')==1
    f.write_text(s.replace('  pio_usb_host_frame();','''  extern void r102_frame_done(uint32_t, uint32_t);
  const uint32_t start = time_us_32();
  pio_usb_host_frame();
  r102_frame_done(start, time_us_32() - start);'''))
PY
for role in ${1:-bravo alpha}; do
    check_stop
    [[ "$role" == bravo || "$role" == alpha ]]
    dir="$b/$role"
    log="$b/$role.log"
    (cmake -S r102 -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCACHE102="$b" -DROLE="$role" \
      -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DPICO_TINYUSB_PATH="$b/tinyusb-next" -DPICO_PIO_USB_PATH="$b/Pico-PIO-USB" &&
      cmake --build "$dir" --target "$role" -j5) > "$log" 2>&1 || {
        grep -E 'error:|failed|overflowed|undefined reference|Error' "$log" | tail -18; exit 1; }
    arm-none-eabi-size "$dir/$role.elf"
    arm-none-eabi-nm "$dir/$role.elf" > "$b/$role.syms"
    ! grep -Eq ' (tuh_(msc|audio|hid|cdc)_|spi_init|i2s_|f_mount|disk_write)' "$b/$role.syms" || exit 1
    (cd "$dir" && sha256sum "$role.uf2")
done
