#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk} SOURCE_DATE_EPOCH=1797897600
: "${WORK:?Set WORK to an absolute scratch directory}"
[[ -e $WORK/inputs/R163/pizero.cmake ]] || bash prepare.sh
python3 snapshot.py "$WORK/inputs/R164/reference/Crossing.mmp" "$WORK/inputs/snapshot.img"
cmake -G Ninja -B "$WORK/arm" -DROOT="$WORK/inputs" -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON
cmake --build "$WORK/arm" -j6
arm-none-eabi-size "$WORK/arm/crossing.elf"
python3 audit.py "$WORK"
