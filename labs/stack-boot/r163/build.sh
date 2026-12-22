#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk} SOURCE_DATE_EPOCH=1797897600
bash prepare.sh
if [ "$#" = 0 ]; then set -- waveshare_rp2040_pizero r9_weact waveshare_rp2040_zero yd163; fi
for b; do
  d=build/$b
  (cmake -G Ninja -B "$d" -DPICO_BOARD="$b" -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON && cmake --build "$d" -j6) >"$d.log" 2>&1 || { grep -E 'error:|Error|undefined reference|overflowed' "$d.log" | head -22 || tail -16 "$d.log";exit 1; }
  arm-none-eabi-size "$d/io163.elf"
done
python3 check.py "$@"
