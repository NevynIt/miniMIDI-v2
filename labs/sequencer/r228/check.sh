#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
p=${FIRMWARE:-/mnt/data/Firmware}
for name in R204 R206; do
  (cd "$p/$name"
   sha=6849d411e40e521fcea0dede41b74fd95253404cb6b25ccfae2bf0a52dd968c6
   if [ "$name" = R204 ]; then sha=9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461; fi
   echo "$sha  SHA256SUMS" | sha256sum -c -
   sha256sum --quiet -c SHA256SUMS)
done
mkdir -p build
flags=(-I"$p/R204/include" -I"$p/R206" -std=c11 -Os -Wall -Wextra -Werror)
src=(transport.c "$p/R206/clock.c")
gcc "${flags[@]}" "${src[@]}" test.c -o build/test
build/test >build/native.csv
diff -u golden.csv build/native.csv
echo "PASS native golden, 8-event edges, atomic rejects, ties, seek, meter and 1,920,000 exact frame checks at 44.1/48 kHz"
${WASM_CC:-/opt/emsdk/upstream/bin/clang} --target=wasm32 -nostdlib "${flags[@]}" "${src[@]}" demo.c -Wl,--no-entry -Wl,--export={reset,run,field,night} -o build/transport.wasm
node parity.cjs
sha256sum build/transport.wasm
arm-none-eabi-gcc --version | head -1
for core in cortex-m0plus cortex-m33; do
  arm-none-eabi-gcc "${flags[@]}" -mcpu="$core" -mthumb -mfloat-abi=soft -ffreestanding -fstack-usage -c transport.c -o "build/$core.o"
  arm-none-eabi-size "build/$core.o"
  cat "build/$core.su"
  arm-none-eabi-nm -u "build/$core.o"
  arm-none-eabi-objcopy -O binary -j .text "build/$core.o" "build/$core.bin"
  sha256sum "build/$core.bin"
done
lab="$p/R206/deps"
gcc "${flags[@]}" -c transport.c -o build/transport.o
gcc "${flags[@]}" -c "$p/R206/clock.c" -o build/clock.o
g++ -std=c++17 -O2 -I"$p/R204/include" -I"$p/R206" -I"$lab/include" -I"$lab/r160" reference.cpp build/{clock,transport}.o "$lab"/src/{editor,record,player,transport}.cpp -o build/reference
build/reference
# Link the helpers too for a code footprint. This is not a bootable image.
for core in cortex-m0plus cortex-m33; do
  arm-none-eabi-gcc -mcpu="$core" -mthumb -mfloat-abi=soft -nostartfiles -Wl,-e,p05_block -Wl,-Ttext=0x20000000 "build/$core.o" -o "build/$core.elf"
  arm-none-eabi-size "build/$core.elf"
  test -z "$(arm-none-eabi-nm -u "build/$core.elf")"
  arm-none-eabi-objcopy -O binary "build/$core.elf" "build/$core-linked.bin"
  sha256sum "build/$core-linked.bin"
done
