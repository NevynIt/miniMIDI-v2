#!/usr/bin/env bash
# Called by the lab's existing standalone page builder.
set -euo pipefail
cd "$(dirname "$0")"
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
export PYTHONDONTWRITEBYTECODE=1
b=$(realpath "$1")/r114
mkdir "$b"
cache=${PROBE_CACHE:-/workspace/labs/probe-hub/labs/probe-hub/build}
git -C "$cache/tinyusb-next" archive dae3f9a366bfcddbf9dcf1b48d7500286a849539 src | tar -xf - -C "$b"
git -C ../../.. archive 7abeff13487f99edf4a90ba75ce760a6afa2f92e labs/usb-descriptors/{pico-drive,firmware/tusb_config.h} | tar -xf - -C "$b"
u="$b/labs/usb-descriptors"
python3 "$u/pico-drive/pack.py" "$b/drive_image.h" media/START.HTM media/RECOVER.TXT --label MMLAUNCH
python3 "$u/pico-drive/pack.py" "$b/part.h" media/TEST.HTM --label SIMCARD
python3 fixture.py "$b"
python3 "$u/pico-drive/check.py" "$b/drive_image.img" "$b/flash"
# Device descriptors are irrelevant for the direct-callback model.
printf '#define MM_MAX_PACKET 196\n#define MM_CHANNELS 2\n#define MM_AUDIO_LEN 180\n' > "$b/profile.h"
em++ -Oz -std=c++17 -I. -Isim -I"$b" -I"$u" -I"$b/src" disk.cpp sim/browser.cpp --no-entry \
  -sSTANDALONE_WASM -sFILESYSTEM=0 -sEXPORTED_FUNCTIONS=_mount,_capacity,_eject,_sector,_mutation -o "$b/disk.wasm"
