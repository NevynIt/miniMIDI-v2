#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
p=${FIRMWARE:-/mnt/data/Firmware}
for name in R204 R206 R207 R209 R228; do
  case $name in
  R204) sha=9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461;;
  R206) sha=6849d411e40e521fcea0dede41b74fd95253404cb6b25ccfae2bf0a52dd968c6;;
  R207) sha=bb1389e53d94103b15f03c988a85a5b0852ccb631b7923bc925b49ad5bd612d6;;
  R209) sha=90e7c2749672c06669b2d4d40a0deae0ae53a61e2b95a0cdab3a4238fb91270b;;
  R228) sha=8a0885275c35e5d398c65f9ebd686c814fbc485c1a24c67f4ed67cca2efd1ce1;;
  esac
  (cd "$p/$name"; echo "$sha  SHA256SUMS"|sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
done
mkdir -p build
flags=(-I"$p"/{R204/include,R206,R207,R209/include,R228} -std=c11 -Wall -Wextra -Werror)
src=(timed.c fixture.c "$p"/{R206/clock,R207/memory,R228/transport}.c)
${WASM_CC:-/opt/emsdk/upstream/bin/clang} --target=wasm32 -nostdlib -Oz -fno-builtin "${flags[@]}" "${src[@]}" -Wl,--no-entry,--export=replay,--export=field -o build/timed.wasm
gcc -O2 "${flags[@]}" "${src[@]}" "$p/R209/comm.c" test.c -o build/test
build/test >build/native.csv
node replay.cjs >build/wasm.csv
python3 oracle.py >build/reference.csv
for n in reference native wasm; do diff -u golden.csv "build/$n.csv"; done
echo 'PASS seven golden routes, 21 WASM passes balanced, external clock settles at 100 BPM'
gcc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie "${flags[@]}" "${src[@]}" "$p/R209/comm.c" test.c -o build/safe
build/safe >build/safe.csv
diff -u golden.csv build/safe.csv
sha256sum build/timed.wasm
arm-none-eabi-gcc --version | head -1
for core in cortex-m0plus cortex-m33; do
  arm=(-mcpu="$core" -mthumb -mfloat-abi=soft -Os -ffreestanding)
  arm-none-eabi-gcc "${flags[@]}" "${arm[@]}" -fstack-usage -c timed.c -o "build/$core.o"
  arm-none-eabi-size "build/$core.o"
  cat "build/$core.su"
  arm-none-eabi-nm -u "build/$core.o"
  arm-none-eabi-gcc "${flags[@]}" "${arm[@]}" -ffunction-sections -nostartfiles -Wl,--gc-sections,-e,p02_block,-Ttext=0x20000000 "build/$core.o" "$p/R207/memory.c" -o "build/$core.elf"
  arm-none-eabi-size "build/$core.elf"
  test -z "$(arm-none-eabi-nm -u "build/$core.elf")"
  arm-none-eabi-objcopy -O binary "build/$core.elf" "build/$core.bin"
  sha256sum "build/$core.bin"
done
lab="$p/R206/deps"
for file in "${src[@]}"; do gcc -O2 "${flags[@]}" -c "$file" -o "build/$(basename "$file").o"; done
g++ -std=c++17 -O2 -I"$lab/include" reference.cpp build/{timed,fixture,clock,memory,transport}.c.o "$lab"/src/{editor,record,player,transport}.cpp -o build/reference
build/reference
