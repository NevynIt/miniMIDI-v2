#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
sha256sum --quiet -c pins.sha256
mkdir -p build
flags=(-Idep -std=c11 -pedantic -Wall -Wextra -Werror)
gcc "${flags[@]}" -Os panel.c dep/control.c test.c -o build/test
build/test
gcc "${flags[@]}" -Os panel.c dep/control.c demo.c -o build/demo
build/demo < inputs.txt > build/native.csv
diff -u golden.csv build/native.csv
gcc "${flags[@]}" -no-pie -O1 -fsanitize=address,undefined -fno-sanitize-recover=all panel.c dep/control.c test.c -o build/safe
build/safe
bash wasm.sh
node replay.cjs >build/wasm.csv
diff -u golden.csv build/wasm.csv
echo 'PASS exact PC and WASM actions'
for cpu in native cortex-m0plus cortex-m33; do
  prefix=; extra=()
  if [[ $cpu != native ]];then
    prefix=arm-none-eabi-
    extra=(-mthumb -mcpu="$cpu" -mfloat-abi=soft)
  fi
  "${prefix}gcc" --version |sed -n '1p'
  "${prefix}gcc" "${flags[@]}" -ffreestanding -fstack-usage -Os "${extra[@]}" -c panel.c -o build/$cpu.o
  "${prefix}size" build/$cpu.o
  "${prefix}nm" -u build/$cpu.o
  cat build/$cpu.su
  sha256sum build/$cpu.o
done
g++ -Idep -std=c++17 -Wall -Werror -x c++ - -x none build/native.o -o build/import <<'CPP'
#include "panel.h"
int main(){panel_state s{};hc_batch b{};panel_output o{};
return panel_open(&s,1,1,15,19200)||panel_rr(&s,&b,31,0,0,&o);}
CPP
build/import
arm-none-eabi-gcc -Idep -std=c11 -mthumb -mcpu=cortex-m0plus -mfloat-abi=soft -ffreestanding -fsyntax-only -x c - <<'C'
#include "panel.h"
_Static_assert(sizeof(panel_state)==264 && sizeof(panel_output)==968, "ABI");
C
echo 'C++ consumer and Arm layout passed'
sha256sum build/panel.wasm build/demo
