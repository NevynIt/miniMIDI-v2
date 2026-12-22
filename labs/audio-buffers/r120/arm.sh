#!/usr/bin/env bash
# Builds only. Pin the bench identity check and the optional Delta load client.
set -euo pipefail
cd "$(dirname "$0")/.."
export PICO_SDK_PATH="${PICO_SDK_PATH:-/opt/pico-sdk}"
out="$PWD/build/r120/arm"
if [[ ${R109_PANEL:-OFF} == ON ]]; then out="$PWD/build/r109/arm"; fi
pin="$out/pins"
mkdir -p "$pin"
for file in halo.hpp bus.hpp; do
    git show "2108a8d2c362:labs/stack-boot/r104/$file" > "$pin/$file"
done
git show 70a041285976:labs/probe-hub/r95/handoff.json | python3 -c '
import json,sys
records=json.load(sys.stdin)["installed"]
print("constexpr const char *ids[]={"+",".join(json.dumps(records[k]["uid"]) for k in "ABCD")+"};")
' > "$pin/ids.hpp"
for board in r9_weact pico; do
    b="$out/$board"
    cmake -S r120 -B "$b" -G Ninja -DPICO_BOARD="$board" -DR120_PINS="$pin" \
      -DR109_PANEL="${R109_PANEL:-OFF}" -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON
    cmake --build "$b" --parallel "${JOBS:-6}"
    arm-none-eabi-size "$b"/r120_?.elf
done
python3 -B ../probe-hub/bringup/update/upload.py check "$out/pico/r120_D.uf2"
