#!/bin/bash
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")"
w=${WORK:?absolute scratch directory}
mkdir -p "$w/inputs"
if test -d inputs;then
 cp -r inputs/. "$w/inputs/"
else
 f=${FIRMWARE:-/mnt/data/Firmware}
 pins=$PWD/pins.txt
 (cd "$f";sha256sum -c "$pins";for n in 204 207 208 215 230 240 247 263;do (cd R$n;sha256sum --quiet -c SHA256SUMS);done)
 cp -r "$f"/{R204/include/fw.h,R207/memory.{c,h},R208/numeric208.h,R215/async215.{c,h},R230/{pcm.c,pcm.h,ratio.c},R240/action.{c,h},R247/{bank.h,bank.c,prepare.c,pitch.inc},R263/{catalog.c,catalog.h,items.inc,manifest.json,inputs/prepared}} "$w/inputs/"
fi
here=$PWD
(cd "$w/inputs"; python3 "$here/fixture.py" >../samples.inc)
flags=(-std=c11 -I"$w/inputs" -I"$w" -Os -Wall -Wextra -Werror)
src=(library.c demo.c "$w"/inputs/{catalog,action,async215,memory,bank,prepare,pcm,ratio}.c)
gcc "${flags[@]}" -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie "${src[@]}" test.c -o "$w/test"
(cd "$w"; ./test > trace.csv)
for cpu in cortex-m0plus cortex-m33;do
 arm-none-eabi-gcc "${flags[@]}" -ffreestanding -mthumb -mfloat-abi=soft -mcpu=$cpu -fstack-usage -c library.c -o "$w/$cpu.o"
 objs=()
 for unit in action async215 memory catalog; do
   obj="$w/$cpu-$unit.o"
   arm-none-eabi-gcc "${flags[@]}" -ffreestanding -mthumb -mfloat-abi=soft -mcpu=$cpu -fstack-usage -c "$w/inputs/$unit.c" -o "$obj"
   objs+=("$obj")
 done
 arm-none-eabi-ld -r "$w/$cpu.o" "${objs[@]}" -o "$w/$cpu-total.o"
 arm-none-eabi-size "$w/$cpu-total.o"
 arm-none-eabi-nm -u "$w/$cpu-total.o"
 printf '#include "library.h"\nconst unsigned char ui_size[sizeof(library272)]={0};\n' | arm-none-eabi-gcc "${flags[@]}" -I. -mcpu=$cpu -mthumb -mfloat-abi=soft -x c -c -o "$w/$cpu-size.o" -
 arm-none-eabi-nm -S -t d "$w/$cpu-size.o" |grep ui_size
 arm-none-eabi-size "$w/$cpu.o"
 arm-none-eabi-nm -u "$w/$cpu.o"
 cat "$w/$cpu.su"
done
if ! command -v emcc >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1;fi
emcc "${flags[@]}" "${src[@]}" -sSTANDALONE_WASM -sFILESYSTEM=0 --no-entry -sEXPORTED_FUNCTIONS=_act272,_state272,_query272,_audio272 -sSTACK_SIZE=32768 -sINITIAL_MEMORY=262144 -o "$w/browser.wasm"
node parity.mjs "$w" >"$w/data.js"
(cd "$w";sha256sum trace.csv takes.pcm *.o browser.wasm)
if test -f data.js;then cmp data.js "$w/data.js";fi
if test -f golden.txt;then (cd "$w";sha256sum -c "$OLDPWD/golden.txt");fi
