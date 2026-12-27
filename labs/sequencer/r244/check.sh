#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
p=${FIRMWARE:-/mnt/data/Firmware}
for name in R204 R206 R207 R228; do
  case $name in
  R204) sha=9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461;;
  R206) sha=6849d411e40e521fcea0dede41b74fd95253404cb6b25ccfae2bf0a52dd968c6;;
  R207) sha=bb1389e53d94103b15f03c988a85a5b0852ccb631b7923bc925b49ad5bd612d6;;
  R228) sha=8a0885275c35e5d398c65f9ebd686c814fbc485c1a24c67f4ed67cca2efd1ce1;;
  esac
  (cd "$p/$name"; echo "$sha  SHA256SUMS"|sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
done
mkdir -p build
flags=(-I"$p"/{R204/include,R206,R207,R228} -std=c11 -Wall -Wextra -Werror)
tail -n +2 memory.csv | awk -F, '{print "{"$1",{"$3","$4","$5","$6"}},"}' >build/rows.inc
echo '#include "history.h"' | g++ -x c++ -std=c++17 -I"$p"/{R204/include,R206,R207,R228} -fsyntax-only -
src=(history.c fixture.c "$p"/{R206/clock,R207/memory,R228/transport}.c)
${WASM_CC:-/opt/emsdk/upstream/bin/clang} --target=wasm32 -nostdlib -Oz -fno-builtin "${flags[@]}" "${src[@]}" -Wl,--no-entry,--export=replay,--export=field -o build/history.wasm
gcc -O2 "${flags[@]}" "${src[@]}" test.c -o build/test
build/test >build/native.csv
node replay.cjs >build/wasm.csv
diff -u build/native.csv build/wasm.csv
head -69 build/native.csv | diff -u memory.csv -
awk -F, 'BEGIN{OFS=","}NR>1&&$1>=368640{$1=368640+int(($1-368640)*15/16)}1' memory.csv >build/mixed.csv
tail -69 build/native.csv | diff -u build/mixed.csv -
echo 'PASS R92 replay, mixed bars, wrap, held state, overflow, short history and key capacity, 44.1 kHz fractional cuts, FIFO, exact Stop, 128/129, invalid block'
gcc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie "${flags[@]}" "${src[@]}" test.c -o build/safe
build/safe >build/safe.csv
diff -u build/native.csv build/safe.csv
sha256sum build/history.wasm
arm-none-eabi-gcc --version | head -1
for core in cortex-m0plus cortex-m33; do
  arm=(-mcpu="$core" -mthumb -mfloat-abi=soft -Os -ffreestanding)
  arm-none-eabi-gcc "${flags[@]}" "${arm[@]}" -fstack-usage -c history.c -o "build/$core.o"
  arm-none-eabi-size "build/$core.o"
  cat "build/$core.su"
  arm-none-eabi-nm -u "build/$core.o"
  arm-none-eabi-gcc "${flags[@]}" "${arm[@]}" -ffunction-sections -nostartfiles -Wl,--gc-sections,-e,p07_capture,-Ttext=0x20000000 "build/$core.o" "$p/R207/memory.c" -o "build/$core.elf"
  arm-none-eabi-size "build/$core.elf"
  test -z "$(arm-none-eabi-nm -u "build/$core.elf")"
  arm-none-eabi-objcopy -O binary "build/$core.elf" "build/$core.bin"
  sha256sum "build/$core.bin"
done
