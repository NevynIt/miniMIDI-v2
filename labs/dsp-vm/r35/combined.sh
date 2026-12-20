#!/usr/bin/env bash
# Overlay a disposable copy of the exact R17 unified Studio. ELF only.
set -euo pipefail
cd "$(dirname "$0")/.."
b="$PWD/build-r35"
u="$b/full/labs/usb-descriptors"
stop() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
stop
if [[ ! -f build-r17/native-pico2.nm ]]; then bash r17/integration.sh; fi
if [[ ${1:-} != --fast ]];then
    mkdir -p "$u"
    (cd build-r17/full/labs/usb-descriptors; tar --exclude=./build/pico2 --exclude=./build/studio-sim -cf - .) | tar -xf - -C "$u"
    python3 -B r35/overlay.py
fi
stop
arm=(-mcpu=cortex-m33 -march=armv8-m.main+fp+dsp -mthumb -mfloat-abi=softfp -mcmse)
arm-none-eabi-gcc "${arm[@]}" -c "$b/imports.S" -o "$b/imports.o"
sed 's/build-r18/build-r35/g; s/in pico2 pico;/in pico2;/' r18/arm.sh > "$b/arm.sh"
for pages in 16 24 64; do
    stop
    arm-none-eabi-g++ -std=gnu++20 -I"$b" -Ir35 -Iinclude -Iinclude/dsp -Ddsp=r35exec \
      -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_FM_WEIGHT_BITS=15 \
      -DDSP_FM_ROUND=1 -DDSP_NATIVE_CHAIN=1 -DR35_PAGES="$pages" "${arm[@]}" -O3 -ffunction-sections \
      -fdata-sections -fno-rtti -fno-exceptions -c r35/combined.cpp -o "$b/combined.o"
    bash "$b/arm.sh" "pool$pages" > "$b/unified.log" 2>&1 || { tail -16 "$b/unified.log" | cut -c1-170; exit 1; }
    cp "$u/build/pico2/mm_usb.elf" "$b/pool$pages.elf"
    tail -3 "$b/unified.log"
done
