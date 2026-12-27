#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
bash check.sh
export LC_ALL=C
uname -m
gcc --version |head -1
arm-none-eabi-gcc --version |head -1
for cpu in cortex-m0plus cortex-m33; do
    d=build/$cpu
    mkdir -p "$d"
    for src in runner.c examples/*.c; do
        arm-none-eabi-gcc -std=c11 -Iinclude -Os -mthumb -mcpu=$cpu -mfloat-abi=soft -ffreestanding -fstack-usage -c "$src" -o "$d/$(basename "$src" .c).o"
    done
    arm-none-eabi-size "$d"/*.o
    arm-none-eabi-nm -u "$d"/*.o
    cat "$d"/*.su
    sha256sum "$d"/*.o
done
size build/{runner,pb,rr,call}.o build/replay
cat build/{runner,pb,rr,call}.su build/replay-demo.su
wc -c build/trace.wasm
sha256sum build/{runner,pb,rr,call}.o build/replay build/trace.wasm golden.csv
