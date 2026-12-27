#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
T=${R204:-/mnt/data/Firmware/R204}
(cd "$T"; echo "9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461  SHA256SUMS"|sha256sum -c -; sha256sum --quiet -c SHA256SUMS; grep -q 1ce55d19b1374744b0a157f0f4a245b5cda60c47 REVISION)
mkdir -p out
flags=(-std=c++17 -Os -mthumb -mfloat-abi=soft -ffreestanding -fno-exceptions -fno-rtti -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-builtin -fno-optimize-sibling-calls -I../r35 -I"$T/include" -fstack-usage)
for cpu in cortex-m0plus cortex-m33; do
 for file in voice ../r35/envelope; do
  arm-none-eabi-g++ -mcpu="$cpu" "${flags[@]}" -c "$file.cpp" -o "out/$cpu-${file##*/}.o"
 done
done
python3 -B pack.py
cmp pulse.json out/pulse.json
cc -std=c11 -I"$T/include" -c "$T/runner.c" -o out/runner.host
c++ -std=c++17 -I"$T/include" -I../r35 test.cpp voice.cpp ../r35/envelope.cpp out/runner.host -o out/test
out/test > out/pcm.txt
python3 -B check.py
cmp golden.txt out/pcm.txt
if ! command -v em++ >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null;fi
emcc -I"$T/include" -c "$T/runner.c" -o out/runner.wasm.o
em++ -O2 -std=c++17 -I"$T/include" -I../r35 test.cpp voice.cpp ../r35/envelope.cpp out/runner.wasm.o --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_replay -o out/test.wasm
node compare.cjs
python3 -B page.py
