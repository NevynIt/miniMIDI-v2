#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
sha256sum --quiet -c pins.sha256
mkdir -p build
flags=(-std=c11 -pedantic -Wall -Wextra -Werror -Ifixture/include)
gcc "${flags[@]}" -Os pixel.c test.c -o build/test
build/test
g++ -std=c++17 -Wall -Werror -fsyntax-only -x c++ - <<'CPP'
#include "pixel.h"
static_assert(PX_VERSION==1 && PX_QUANTUM==256);
CPP
gcc "${flags[@]}" -Os pixel.c fixture/runner.c trace.c -o build/run
python3 decode.py
build/run <build/start.rgb >build/native.csv
diff -u golden.csv build/native.csv
python3 golden.py
gcc "${flags[@]}" -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all -O1 pixel.c test.c -o build/safe
build/safe
bash wasm.sh
node parity.cjs >build/wasm.csv
diff -u golden.csv build/wasm.csv
echo 'R204 PC and WASM traces match. Both completions match native frame bytes.'
for cpu in native cortex-m0plus cortex-m33; do
  cc=gcc; prefix=; extra=()
  if [[ $cpu != native ]];then
    prefix=arm-none-eabi-
    cc=${prefix}gcc
    extra=(-mthumb -mcpu="$cpu" -mfloat-abi=soft)
  fi
  "$cc" --version |sed -n '1p'
  "$cc" "${flags[@]}" -ffreestanding -fstack-usage -Os "${extra[@]}" -c pixel.c -o build/$cpu.o
  "${prefix}size" build/$cpu.o
  "${prefix}nm" -u build/$cpu.o
  cat build/$cpu.su
  sha256sum build/$cpu.o
done
sha256sum build/pixel.wasm build/run
gcc "${flags[@]}" -Os pixel.c example.c -o build/example
build/example
arm-none-eabi-gcc -std=c11 -mthumb -mcpu=cortex-m0plus -mfloat-abi=soft -ffreestanding -fsyntax-only -x c - <<'C'
#include "pixel.h"
_Static_assert(sizeof(px_view)==20 && sizeof(px_job)==28 && sizeof(px_sink)==100, "ABI");
C
echo 'Minimal consumer and Arm 20/28/100-byte view/job/sink layout passed'
