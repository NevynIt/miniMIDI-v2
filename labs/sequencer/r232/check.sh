#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
p=${FIRMWARE:-/mnt/data/Firmware}
for name in R204 R206 R207; do
  case $name in
  R204) sha=9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461;;
  R206) sha=6849d411e40e521fcea0dede41b74fd95253404cb6b25ccfae2bf0a52dd968c6;;
  R207) sha=bb1389e53d94103b15f03c988a85a5b0852ccb631b7923bc925b49ad5bd612d6;;
  esac
  (cd "$p/$name"; echo "$sha  SHA256SUMS"|sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
done
mkdir -p build
flags=(-I"$p"/{R204/include,R206,R207} -std=c11 -Wall -Wextra -Werror)
src=(tape.c fixture.c "$p"/{R206/clock,R207/memory}.c)
${WASM_CC:-/opt/emsdk/upstream/bin/clang} --target=wasm32 -nostdlib -Oz -fno-builtin "${flags[@]}" "${src[@]}" -Wl,--no-entry,--export=audio,--export=turn,--export=info,--export=prepare -o build/tape.wasm
reel=../build/r141/reel.js
if [ ! -f "$reel" ]; then reel="$p/R232/reel.js"; fi
if [ -f reel.js ]; then reel=reel.js; fi
echo "b38ac50624d837276e3a23bb16d1b0f3cea6a7cd5369661d8abea6df48746524  $reel"|sha256sum --quiet -c -
cp "$reel" build/reel.js
node trace.cjs
echo "36698d017820f70aa812fb60e70bdfbc6e954654b50ec25a0b4bf1d129ac13e7  build/gold.raw" | sha256sum --quiet -c -
gcc -O2 "${flags[@]}" "${src[@]}" test.c -o build/test
build/test
gcc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie "${flags[@]}" "${src[@]}" test.c -o build/safe
build/safe
sha256sum build/{tape.wasm,dry.raw,gold.raw}
arm-none-eabi-gcc --version | head -1
for core in cortex-m0plus cortex-m33; do
  arm=(-mcpu="$core" -mthumb -mfloat-abi=soft -Os -ffreestanding)
  arm-none-eabi-gcc "${flags[@]}" "${arm[@]}" -fstack-usage -c tape.c -o "build/$core.o"
  arm-none-eabi-size "build/$core.o"
  cat "build/$core.su"
  arm-none-eabi-nm -u "build/$core.o"
  arm-none-eabi-gcc "${flags[@]}" "${arm[@]}" -ffunction-sections -nostartfiles -Wl,--gc-sections,-e,p21_block,-Ttext=0x20000000 "build/$core.o" "$p/R207/memory.c" -o "build/$core.elf"
  arm-none-eabi-size "build/$core.elf"
  test -z "$(arm-none-eabi-nm -u "build/$core.elf")"
  arm-none-eabi-objcopy -O binary "build/$core.elf" "build/$core.bin"
  sha256sum "build/$core.bin"
  echo '#include "tape.h"
char tape_state[sizeof(p21_tape)];' | arm-none-eabi-gcc "${flags[@]}" "${arm[@]}" -x c -c - -o "build/$core-size.o"
  arm-none-eabi-size "build/$core-size.o"
done
