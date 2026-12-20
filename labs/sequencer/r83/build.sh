#!/usr/bin/env bash
# Offline only. No flasher or physical route in this build.
set -euo pipefail
cd "$(dirname "$0")/.."
live() { test ! -e /tmp/minimidi-watch-20261219/STOP && test ! -L /tmp/minimidi-watch-20261219/STOP; }
live
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
b=build/r83
mkdir -p "$b"
make -j3 r47-trace
python3 r83/prepare.py
table=../usb-descriptors/ensemble/dsp-vm/tools
python3 "$table/table.py" "$b/sine.inc" 1 16
python3 "$table/fm_table.py" "$b/fm.inc"
live
flags=(-std=c++20 -Os -ffp-contract=off -fno-rtti -fno-exceptions -ffunction-sections -fdata-sections
  -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DMM_STUDIO=1 -DMM_DUET=1
  -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DDSP_NATIVE_CHAIN=1 -I"$b" -I../usb-descriptors/ensemble/dsp-vm/include
  -Iinclude -Ir47 -Ibuild/r47 r83/desktop.cpp "$b/vm.cpp" src/{editor,player,record,transport}.cpp)
if [[ ${1:-} != arm ]]; then
  g++ "${flags[@]}" -Wl,--gc-sections -o "$b/native"
  em++ "${flags[@]}" --no-entry -sENVIRONMENT=node -sMODULARIZE=1 -sEXPORTED_FUNCTIONS=_execute,_samples \
    -sSTACK_SIZE=524288 -sFILESYSTEM=0 -o "$b/offline.js"
fi
if [[ ${1:-} != host ]]; then
  for board in pico pico2; do
    live
    cmake -G Ninja -S r83 -B "$b/$board" -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release \
      -DPICO_NO_PICOTOOL=1 -DFETCHCONTENT_FULLY_DISCONNECTED=ON
    cmake --build "$b/$board" --parallel 4
    arm-none-eabi-size "$b/$board/night.elf"
    arm-none-eabi-nm -nS "$b/$board/night.elf" > "$b/$board/night.nm"
    sha256sum "$b/$board/night.bin"
  done
fi
