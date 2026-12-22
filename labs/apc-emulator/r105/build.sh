#!/usr/bin/env bash
# R95 profile only. No target access.
set -euo pipefail
cd "$(dirname "$0")/.."
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
if [[ ${1:-} != fast ]]; then bash r101/build.sh; fi
out=build/r105/ram
mkdir -p "$out"
cmake -S r105 -B "$out" -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=weact_r80 \
    -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DPICO_TINYUSB_PATH="$PWD/build/live/tinyusb-next" >"$out.config" 2>&1 || { tail -30 "$out.config"; exit 1; }
cmake --build "$out" -j6 >"$out.log" 2>&1 || { tail -20 "$out.log" | cut -c1-245; grep -E 'error:|failed|overflowed|undefined reference' "$out.log" | head -20; exit 1; }
arm-none-eabi-size "$out/apc_live.elf"
sha256sum "$out/apc_live.uf2"
