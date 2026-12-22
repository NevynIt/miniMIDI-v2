#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
test ! -e /tmp/minimidi-watch-20261219/STOP
export SOURCE_DATE_EPOCH=1797897600
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
(cd ../r123 && python3 -B lean.py)
python3 -B panel.py
python3 -B ../r104/setup.py
for board in pico r9_weact; do
    d=build/$board
    cmake -S . -B "$d" -G Ninja -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON > "$d.config" 2>&1 || { tail -20 "$d.config"; exit 1; }
    cmake --build "$d" -j5 > "$d.log" 2>&1 || { grep -E 'error:|failed|overflowed|undefined reference|multiple definition' "$d.log"|head -18;exit 1; }
    arm-none-eabi-size "$d"/q_?.elf
done
sha256sum build/{pico,r9_weact}/q_?.uf2
../../probe-hub/bringup/delta check build/pico/q_D.uf2
