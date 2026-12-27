#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source env.sh
bash build.sh
gcc "${flags[@]}" -g -O1 -fsanitize=address,undefined -no-pie "${src[@]}" test.c -o build/test
build/test <reports.csv >build/native.csv
node replay.cjs >build/wasm.csv
for i in native wasm;do diff -u golden.csv build/$i.csv;echo "$i golden PASS";done
echo '#include "mapper.h"' | g++ -x c++ -std=c++17 "${flags[@]:1}" -fsyntax-only -
arm-none-eabi-gcc --version|head -1
for cpu in cortex-m0plus cortex-m33;do
 arm-none-eabi-gcc "${flags[@]}" -Os -mcpu=$cpu -mthumb -mfloat-abi=soft -ffreestanding -fstack-usage -c mapper.c -o build/$cpu.o
 arm-none-eabi-size build/$cpu.o
 arm-none-eabi-nm -u build/$cpu.o
 cat build/$cpu.su
done
sha256sum build/cortex-*.o build/mapper.wasm
