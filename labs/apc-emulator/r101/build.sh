#!/usr/bin/env bash
# Build only. No devices, reset or deployment.
set -euo pipefail
cd "$(dirname "$0")/.."
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
out=$PWD/build/r101
mkdir -p "$out"
record=$(bash performance/roles.sh)
[[ $record =~ ^ROLES\ [0-7]{64}$ ]]
printf 'inline constexpr char kitDefinition[] = "%s";\n' "$record" >"$out/kit_roles.inc"
python3 - "$out" <<'PY'
from pathlib import Path
import zlib,sys
b=Path("r101/r99/BANK.BIN").read_bytes()
assert len(b)==16252 and zlib.crc32(b)==0x3cc6d644
(Path(sys.argv[1])/"embedded.hpp").write_text("namespace mmb1 { inline constexpr uint8_t embedded[] = {\n"+"\n".join(",".join(map(str,b[i:i+32]))+"," for i in range(0,len(b),32))+"\n}; }\n")
PY
if [[ ${1:-safe} == prepare ]]; then exit 0; fi
usb=../usb-descriptors
cache=${PROBE_CACHE:-/workspace/labs/probe-hub/labs/probe-hub/build}
extract_usb_source() {
  local source=$PWD/build/live/$1
  if [[ ! -e "$source/$2" ]]; then
    mkdir -p "$source"
    git -C "$cache/$1" archive "$2" | tar -xf - -C "$source"
    touch "$source/$2"
  fi
}
extract_usb_source tinyusb-next dae3f9a366bfcddbf9dcf1b48d7500286a849539
extract_usb_source Pico-PIO-USB b186e36bea0f3bcc2ee94ca1fa81e7f71281443a
g++ -std=c++17 -O2 "$usb"/src/{profile,main}.cpp -o "$out/profile"
"$out/profile" --midi 4 2 'miniMIDI APC' >"$out/profile.json"
python3 -c 'import json,sys; p=json.load(sys.stdin); assert not p["errors"]; print(p["header"])' <"$out/profile.json" >"$out/profile.h"
bash performance/build.sh web
python3 "$usb"/pico-drive/pack.py "$out/drive_image.h" build/live/APC-Live.html --label APCLIVE
build_profile() {
  local dir=$out/$1
  cmake -S performance -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=weact_r80 -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
    -DAPC_R101=ON -DR101_HOST="$2" -DR101_SPEAKER="$3" \
    -DPICO_TINYUSB_PATH="$PWD/build/live/tinyusb-next" -DPICO_PIO_USB_PATH="$PWD/build/live/Pico-PIO-USB" >"$dir.config" 2>&1 || { tail -30 "$dir.config"; exit 1; }
  cmake --build "$dir" -j5 >"$dir.log" 2>&1 || { grep -E 'error:|failed|overflowed|undefined reference' "$dir.log" | head -20; exit 1; }
  arm-none-eabi-size "$dir/apc_live.elf"
  sha256sum "$dir/apc_live.uf2"
}
build_profile safe OFF OFF
if [[ ${1:-safe} == matrix ]]; then
  # Cross-link only. No clearance for any of the following lab profiles.
  build_profile link-host ON OFF
  build_profile link-speaker OFF ON
  build_profile link-both ON ON
fi
