#!/usr/bin/env bash
# Offline WeAct link. Native USB device, OLED and Halo. No flashing or device access.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e $stop && ! -L $stop ]]
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
# The SDK puts __DATE__ into standard_binary_info.c. Ninja does not track
# SOURCE_DATE_EPOCH, so invalidate only that generated object on a rerun.
refresh_sdk_date() {
  local objects=$1/CMakeFiles/apc_live.dir
  if [[ -d "$objects" ]]; then
    find "$objects" -type f -name standard_binary_info.c.o -delete
  fi
}
if [[ ${1:-} != fast ]]; then
  bash r135/prepare.sh
  refresh_sdk_date build/r101/safe
  refresh_sdk_date build/r105/ram
  SOURCE_DATE_EPOCH=1797811200 bash r105/build.sh # R101 and R105, 2026-12-21 UTC
  python3 r101/check.py safe r105
fi
export SOURCE_DATE_EPOCH=1797897600 # R135, 2026-12-22 UTC
out=build/r135/arm
direct=OFF
if [[ ${2:-} == direct ]]; then direct=ON; out=build/r135/direct; fi
mkdir -p "$out"
refresh_sdk_date "$out"
cmake -S r105 -B "$out" -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=weact_r80 -DAPC_LIBRARY=ON -DAPC_DIRECT_READER="$direct" \
    -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DPICO_TINYUSB_PATH="$PWD/build/live/tinyusb-next" >"$out.config" 2>&1 || { tail -30 "$out.config"; exit 1; }
cmake --build "$out" -j6 >"$out.log" 2>&1 || { tail -15 "$out.log" | cut -c1-245; grep -E 'error:|failed|overflowed|undefined reference' "$out.log" | head -15; exit 1; }
arm-none-eabi-size "$out/apc_live.elf"
arm-none-eabi-nm -C "$out/apc_live.elf" | grep -E 'HeapLimit|__bss_end|atlasSource|nightMMI'
sha256sum "$out/apc_live.uf2"
