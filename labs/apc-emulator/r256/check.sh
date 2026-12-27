#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source env.sh
bash build.sh
gcc "${flags[@]}" -Os "${src[@]}" demo.c -o build/demo
build/demo < inputs.txt >build/native.csv
diff -u golden.csv build/native.csv
node parity.cjs >build/wasm.csv
diff -u golden.csv build/wasm.csv
echo 'PASS exact native/WASM golden trace'
gcc "${flags[@]}" -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all "${src[@]}" test.c -o build/test
build/test
for cpu in native cortex-m0plus cortex-m33; do
 prefix=;extra=()
 if [[ $cpu != native ]];then
  prefix=arm-none-eabi-
  extra=(-mthumb -mcpu="$cpu" -mfloat-abi=soft)
 fi
 "${prefix}gcc" --version |sed -n '1p'
 "${prefix}gcc" "${flags[@]}" -ffreestanding -fstack-usage -Os "${extra[@]}" -c apc.c -o build/$cpu.o
 "${prefix}size" build/$cpu.o
 "${prefix}nm" -u build/$cpu.o
 cat build/$cpu.su
 sha256sum build/$cpu.o
done
g++ "${flags[@]:1}" -std=c++17 -x c++ -fsyntax-only - <<'CPP'
#include "apc.h"
static_assert(APC_VERSION==1 && APC_BUDGET==8);
CPP
arm-none-eabi-gcc "${flags[@]}" -mthumb -mcpu=cortex-m0plus -fsyntax-only -x c - <<'C'
#include "apc.h"
_Static_assert(sizeof(apc_surface)==244,"ABI");
C
sha256sum build/{apc.wasm,demo}
