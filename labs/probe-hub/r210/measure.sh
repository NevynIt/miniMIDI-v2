#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export LC_ALL=C
bash check.sh
uname -m
gcc --version|head -1
arm-none-eabi-gcc --version|head -1
size build/control.o
cat build/control.su
for cpu in cortex-m0plus cortex-m33; do
    arm-none-eabi-gcc -std=c11 -Iinclude -Os -mthumb -mcpu=$cpu -mfloat-abi=soft -ffreestanding -fstack-usage -c control.c -o build/$cpu.o
    arm-none-eabi-size build/$cpu.o
    arm-none-eabi-nm -u build/$cpu.o
    cat build/$cpu.su
done
wc -c build/controls.wasm
sha256sum build/{control,cortex-m0plus,cortex-m33}.o build/replay build/controls.wasm golden.csv
