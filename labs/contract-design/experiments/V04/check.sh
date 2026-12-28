#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
w=$(mktemp -d)
trap 'rm -rf "$w"' EXIT
python3 pins.py "$w" >"$w/meta"
flags=(-std=c++17 -Wall -Wextra -Werror -I"$w/contracts" -O2 -fno-exceptions -fno-rtti)
echo '#include "range.hpp"'|g++ "${flags[@]}" -x c++ -fsyntax-only -
g++ "${flags[@]}" -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie sim.cpp -o "$w/safe"
"$w/safe" | cmp - golden.csv
g++ "${flags[@]}" sim.cpp -o "$w/pc"
"$w/pc" | cmp - golden.csv
sdk=${PICO_SDK_PATH:-/opt/pico-sdk}
for chip in rp2040 rp2350;do
 cpu=cortex-m0plus
 if [[ $chip == rp2350 ]];then cpu=cortex-m33;fi
 arm-none-eabi-g++ "${flags[@]}" -mcpu=$cpu -mthumb -Os -ffreestanding -fstack-usage -I"$sdk/src/$chip/hardware_regs/include" -c dma.cpp -o "$w/$chip.o"
 arm-none-eabi-g++ "${flags[@]}" -mcpu=$cpu -mthumb -Os -ffreestanding -I"$sdk/src/$chip/hardware_regs/include" -DLAYOUT -c dma.cpp -o "$w/layout.o"
 arm-none-eabi-nm -S --radix=d "$w/layout.o"|grep _bytes
 test -z "$(arm-none-eabi-nm -u "$w/$chip.o")"
 (cd "$w";arm-none-eabi-size "$chip.o";arm-none-eabi-nm -u "$chip.o";arm-none-eabi-objdump -drC "$chip.o" > dis;grep -c 'dmb' dis;awk -F '\t' '{if($2>m)m=$2}END{print "largest frame",m}' "$chip.su")
done
/opt/emsdk/upstream/emscripten/em++ "${flags[@]}" sim.cpp --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_replay,_output -o "$w/run.wasm"
cmp "$w/run.wasm" run.wasm
node verify.cjs
