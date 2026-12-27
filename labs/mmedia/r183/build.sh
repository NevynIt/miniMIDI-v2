#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk} SOURCE_DATE_EPOCH=1797897600
: "${WORK:?Set WORK to an absolute scratch directory}"
[[ -e $WORK/inputs/R163/pizero.cmake ]] || bash prepare.sh
python3 snapshot.py "$WORK/inputs/R164/reference/Crossing.mmp" "$WORK/inputs/snapshot.img"
for b in waveshare_rp2040_pizero r9_weact waveshare_rp2040_zero yd163; do
cmake -G Ninja -B "$WORK/$b" -DPICO_BOARD=$b -DROOT="$WORK/inputs" -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON
cmake --build "$WORK/$b" -j8
done
