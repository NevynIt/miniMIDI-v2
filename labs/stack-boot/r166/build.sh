#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk} SOURCE_DATE_EPOCH=1797897600
bash prepare.sh
if (($#==0));then set -- r9_weact waveshare_rp2040_zero yd163;fi
for board;do
 case "$board" in r9_weact|waveshare_rp2040_zero|yd163) ;; *) exit 2;; esac
 dir=build/${PROJECT:+boot-}$board
 mkdir -p "$dir"
 python3 - "${PROJECT:-inputs/common/reference/Crossing.mmp}" "$dir/data.inc" <<'PY'
import sys,pathlib
b=pathlib.Path(sys.argv[1]).read_bytes()
assert b[:4]==b'MMP1' and len(b)<=600000
pathlib.Path(sys.argv[2]).write_text(''.join(f'{v},' for v in b))
PY
 (cmake -G Ninja -B "$dir" -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON && cmake --build "$dir" -j6) >"$dir.log" 2>&1 || { grep -E 'error:|Error|undefined reference|overflowed' "$dir.log" |head -14||tail -8 "$dir.log";exit 1; }
 arm-none-eabi-size "$dir/crossing.elf"
 python3 audit.py "$board" "${PROJECT:-inputs/common/reference/Crossing.mmp}"
done
