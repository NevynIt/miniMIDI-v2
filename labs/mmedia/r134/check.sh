#!/usr/bin/env bash
# Offline generated media, SDK FatFs (R0.15), existing R12 WASM, Arm objects.
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
if [[ -d node_modules/playwright-core/.local-browsers ]]; then export PLAYWRIGHT_BROWSERS_PATH=0; fi
node r134/fallback.mjs "$work/R134-Lab"
(cd "$work/R134-Lab" && sha256sum --quiet -c SHA256SUMS)
bash r134/wasm.sh >"$work/reader.js"
cmp r134/reader.js "$work/reader.js"
node r134/reference.mjs "$work/case"
here=$PWD
(cd "$work/case" && python3 "$here/r134/fat.py")
for file in "$work"/R134-Lab/{*.dspreset,Waves/*.wav}; do
    cmp "$file" "$work/case/${file#"$work/R134-Lab/"}"
done

pin=7abeff13487f99edf4a90ba75ce760a6afa2f92e
git -C ../.. archive "$pin" labs/probe-hub/bringup/r9_weact.h labs/dsp-vm/sampler/{crc,player}.hpp | tar -xf - -C "$work"
export PICO_SDK_PATH="${PICO_SDK_PATH:-/opt/pico-sdk}"
fat="$PICO_SDK_PATH/lib/tinyusb/lib/fatfs/source"
cp "$fat"/{ff.h,ff.c,ffconf.h,diskio.h,ffunicode.c} "$work/"
sed -i -E 's/^(#define FF_LFN_UNICODE).*/\1 2/;s/^(#define FF_LFN_BUF).*/\1 765/;s/^(#define FF_FS_READONLY).*/\1 1/;s/^(#define FF_FS_TINY).*/\1 1/;s/^(#define FF_VOLUMES).*/\1 1/' "$work/ffconf.h"
san=(-O1 -g -fsanitize=address,undefined -no-pie -fno-sanitize-recover=all)
for src in ff ffunicode; do
    gcc -std=c11 "${san[@]}" -c "$work/$src.c" -o "$work/$src.o"
done
for pages in 16 8; do
    options=(-I"$work/labs/dsp-vm" -I"$work" -Wall -Wextra -Werror -std=c++17 -DR14 -DR12_PAGES="$pages")
    if [[ $pages == 8 ]]; then options+=(-DR134_SMALL); fi
    echo "R12_PAGES=$pages"
    arm-none-eabi-g++ -mcpu=cortex-m33 -mthumb -Os -fno-exceptions -fno-rtti -fstack-usage \
        "${options[@]}" -DR134_FATFS -c r134/example.cpp -o "$work/alpha.o"
    arm-none-eabi-size "$work/alpha.o"
    g++ "${san[@]}" "${options[@]}" r134/test.cpp -o "$work/test"
    g++ "${san[@]}" "${options[@]}" r134/fat.cpp "$work"/{ff,ffunicode}.o -o "$work/fat"
    (cd "$work/case"; "$work/test"; "$work/fat")
done
cmake -S r134 -B "$work/link" -G Ninja -DINPUT="$work" \
    -DCMAKE_BUILD_TYPE=MinSizeRel >"$work/configure.log"
cmake --build "$work/link" --parallel 4 >"$work/build.log" || { tail -60 "$work/build.log"; exit 1; }
arm-none-eabi-size "$work/link/alpha.elf"
arm-none-eabi-nm "$work/link/alpha.elf" >"$work/symbols"
if grep -Eq ' [Tt] (f_write|disk_write)$' "$work/symbols"; then
    echo 'Unexpected filesystem writer' >&2
    exit 1
fi
