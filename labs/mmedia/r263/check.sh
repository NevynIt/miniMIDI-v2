#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
w=${WORK:?set WORK to an absolute scratch directory}
mkdir -p "$w"
if test -d inputs; then
 cp -r inputs/. "$w/"
else
 f=${FIRMWARE:-/mnt/data/Firmware}
 pins=$PWD/pins.txt
 (cd "$f";sha256sum -c "$pins";for n in 204 241 255;do (cd R$n;sha256sum --quiet -c SHA256SUMS);done)
 cp -r "$f"/{R204/include/fw.h,R241/prepared,R255/build/plans.inc} "$w/"
fi
python3 fixture.py "$w"
flags=(-std=c11 -I"$w" -Werror -Wall -Wextra -Os)
gcc "${flags[@]}" -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie catalog.c demo.c test.c -o "$w/test"
"$w/test" >"$w/trace.csv"
for cpu in cortex-m0plus cortex-m33;do
 arm-none-eabi-gcc "${flags[@]}" -ffreestanding -mthumb -mfloat-abi=soft -mcpu=$cpu -fstack-usage -c catalog.c -o "$w/$cpu.o"
 printf '#include "catalog.h"\n_Static_assert(sizeof(item263)==176 && sizeof(binding263)==36 && sizeof(catalog263)==92 && sizeof(call263)==8,"ABI");\n' | arm-none-eabi-gcc "${flags[@]}" -I. -mcpu=$cpu -mthumb -mfloat-abi=soft -ffreestanding -x c -fsyntax-only -
 arm-none-eabi-size "$w/$cpu.o"
 arm-none-eabi-nm -u "$w/$cpu.o"
 cat "$w/$cpu.su"
done
if ! command -v emcc >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1;fi
emcc "${flags[@]}" catalog.c demo.c -sSTANDALONE_WASM -sFILESYSTEM=0 --no-entry -sEXPORTED_FUNCTIONS=_act263,_state263 -sSTACK_SIZE=16384 -sINITIAL_MEMORY=262144 -o "$w/catalog.wasm"
node parity.mjs "$w" >"$w/data.js"
(cd "$w";sha256sum trace.csv manifest.json *.o catalog.wasm)
if test -f data.js;then cmp data.js "$w/data.js";fi
if test -f golden.txt;then (cd "$w";sha256sum -c "$OLDPWD/golden.txt");fi
