#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
p=${FIRMWARE:-/mnt/data/Firmware}
for name in R204 R206 R207 R215 R228 R243; do
  case $name in
  R204) sha=9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461;;
  R206) sha=6849d411e40e521fcea0dede41b74fd95253404cb6b25ccfae2bf0a52dd968c6;;
  R207) sha=bb1389e53d94103b15f03c988a85a5b0852ccb631b7923bc925b49ad5bd612d6;;
  R215) sha=52daf4a9d81d757dc78581627a58c75396b139536f6417028659b648f405c290;;
  R243) sha=76b29e140a76218cf693ae27771fecee836cb8f085d625e74357ea73b2f657bd;;
  R228) sha=8a0885275c35e5d398c65f9ebd686c814fbc485c1a24c67f4ed67cca2efd1ce1;;
  esac
  (cd "$p/$name"; echo "$sha  SHA256SUMS"|sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
done
mkdir -p build
flags=(-I"$p"/{R204/include,R206,R207,R215,R228,R243} -std=c11 -Wall -Wextra -Werror)
src=(edit.c demo.c "$p"/{R206/clock,R207/memory,R215/async215,R228/transport,R243/player}.c)
${WASM_CC:-/opt/emsdk/upstream/bin/clang} --target=wasm32 -nostdlib -Oz -fno-builtin "${flags[@]}" "${src[@]}" -Wl,--no-entry,--export=init,--export=edit,--export=slice,--export=render,--export=field,--export=revision,--export=undoable -o build/edit.wasm
csv=../r92/fixtures/replay.csv
if [ -f memory.csv ]; then csv=memory.csv; fi
echo "6bd9969281124a96ca19e68346955f46f2a0bac09714bf1fbe4a5ae41a461e7d  $csv"|sha256sum --quiet -c -
gcc -pthread -O2 "${flags[@]}" "${src[@]}" test.c -o build/test
build/test "$csv" >build/export.csv
diff -u "$csv" build/export.csv
gcc -O2 "${flags[@]}" "${src[@]}" replay.c -o build/replay
build/replay >build/native.csv
node replay.cjs >build/wasm.csv
diff -u golden.csv build/native.csv
diff -u golden.csv build/wasm.csv
echo 'PASS native and WASM golden: held bar, flip, undo, pad +17 and octave'
gcc -pthread -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie "${flags[@]}" "${src[@]}" test.c -o build/safe
build/safe "$csv" >build/safe.csv
diff -u "$csv" build/safe.csv
sha256sum build/{edit.wasm,export.csv}
arm-none-eabi-gcc --version | head -1
for core in cortex-m0plus cortex-m33; do
  arm=(-mcpu="$core" -mthumb -mfloat-abi=soft -Os -ffreestanding)
  arm-none-eabi-gcc "${flags[@]}" "${arm[@]}" -fstack-usage -c edit.c -o "build/$core.o"
  arm-none-eabi-size "build/$core.o"
  cat "build/$core.su"
  arm-none-eabi-nm -u "build/$core.o"
  arm-none-eabi-objcopy -O binary -j .text "build/$core.o" "build/$core.bin"
  sha256sum "build/$core.bin"
  echo '#include "edit.h"
l04_editor editor;
l04_worker worker;
l04_score score;' | arm-none-eabi-gcc "${flags[@]}" "${arm[@]}" -x c -c - -o "build/$core-size.o"
  arm-none-eabi-nm -S --radix=d "build/$core-size.o"
done
