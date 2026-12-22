#!/usr/bin/env bash
# Offline WeAct link. Native USB device, OLED and Halo. No flashing or device access.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e $stop && ! -L $stop ]]
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
if [[ ${1:-} != fast ]]; then
  bash r135/prepare.sh
  bash r105/build.sh
  python3 r101/check.py safe r105
fi
out=build/r135/arm
direct=OFF
if [[ ${2:-} == direct ]]; then direct=ON; out=build/r135/direct; fi
mkdir -p "$out"
cmake -S r105 -B "$out" -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=weact_r80 -DAPC_LIBRARY=ON -DAPC_DIRECT_READER="$direct" \
    -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DPICO_TINYUSB_PATH="$PWD/build/live/tinyusb-next" >"$out.config" 2>&1 || { tail -30 "$out.config"; exit 1; }
cmake --build "$out" -j6 >"$out.log" 2>&1 || { tail -15 "$out.log" | cut -c1-245; grep -E 'error:|failed|overflowed|undefined reference' "$out.log" | head -15; exit 1; }
arm-none-eabi-size "$out/apc_live.elf"
arm-none-eabi-nm -C "$out/apc_live.elf" | grep -E 'HeapLimit|__bss_end|atlasSource|nightMMI'
sha256sum "$out/apc_live.uf2"
