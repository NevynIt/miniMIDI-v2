#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP
source r118/flags.sh
arm-none-eabi-g++ "${flags[@]}" -mcpu=cortex-m33 -mthumb -march=armv8-m.main+fp+dsp \
 -mfloat-abi=softfp -mcmse -O3 -ffunction-sections -fdata-sections -nostartfiles \
 -Ttests/arm.ld -Wl,--gc-sections --specs=nosys.specs r118/arm.cpp "${engine[@]}" -o "$b/arm"
PYTHONPATH="build/emu:${PYTHONPATH:-}" python3 r118/arm.py |tee "$b/arm.txt"
