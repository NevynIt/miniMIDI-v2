#!/bin/bash
# Called with a fresh private output directory. No devices or network.
set -euo pipefail
cd "$(dirname "$0")"
umask 077
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
export PYTHONDONTWRITEBYTECODE=1
out=$(realpath "$1")
mkdir "$out/r65"
out="$out/r65"
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
git -C ../../.. archive a26b3941703abfce9aa8b159f024fb93729b49cc \
    labs/mmedia/{src,r46,LICENSE,package.json} | tar -xf - -C "$out"
node "$out/labs/mmedia/r46/pack.mjs" build "$out/NIGHT 8"
python3 prepare.py "$out" "${PICO_SDK_PATH:-/opt/pico-sdk}/lib/tinyusb/lib/fatfs/source"
flags=(-I"$out" -ffunction-sections -fdata-sections)
cpp=(-std=c++17 -fno-exceptions -fno-rtti -Wall -Wextra -Werror)
for src in ff ffunicode; do
    gcc -O2 -fPIC -c "$out/$src.c" -o "$out/$src.o"
    emcc -Oz -c "$out/$src.c" -o "$out/$src.wasm.o"
done
g++ -O2 -fPIC -shared -DR65_SEED "${flags[@]}" "${cpp[@]}" store.cpp sandbox.cpp \
    "$out"/{ff,ffunicode}.o -o "$out/test.so"
python3 rehearse.py "$out" seed
em++ -Oz "${flags[@]}" "${cpp[@]}" store.cpp sandbox.cpp "$out"/{ff,ffunicode}.wasm.o \
  --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sEXPORTED_FUNCTIONS=_act,_field,_image,_buffer,_member,_label \
  -o "$out/saves.wasm"
for target in cortex-m0plus cortex-m33; do
    arm=(-Os -mthumb -mcpu="$target" -mfloat-abi=soft -fstack-usage)
    arm-none-eabi-g++ "${arm[@]}" "${flags[@]}" "${cpp[@]}" -c store.cpp -o "$out/$target.o"
    for src in ff ffunicode; do
        arm-none-eabi-gcc "${arm[@]}" "${flags[@]}" -c "$out/$src.c" -o "$out/$target-$src.o"
    done
    # One relocatable service. Only the board's block driver and runtime are external.
    arm-none-eabi-ld -r "$out/$target.o" "$out/$target-ff.o" "$out/$target-ffunicode.o" \
        -o "$out/$target-fatfs.o"
    arm-none-eabi-size "$out/$target.o" "$out/$target-fatfs.o"
done
