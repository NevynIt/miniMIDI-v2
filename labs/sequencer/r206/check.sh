#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
provider=${R204:-/mnt/data/Firmware/R204}
(cd "$provider"; echo '9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461  SHA256SUMS' | sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
mkdir -p build
flags=(-I"$provider/include" -std=c11 -O2 -Wall -Wextra -Werror)
gcc "${flags[@]}" -c clock.c -o build/clock.o
gcc "${flags[@]}" -I"$provider" test.c build/clock.o "$provider"/{runner,examples/{pb,rr,call}}.c -o build/test
build/test >build/native.csv
diff -u golden.csv build/native.csv
echo 'PASS native golden, R204 cases 0–4, 134217730 ticks, wrap, refusal, restart'
lab=..
if [ -d deps ]; then lab=deps; fi
g++ -std=c++17 -O2 -I"$provider/include" -I"$lab/include" -I"$lab/r160" tempo.cpp build/clock.o "$lab"/src/{editor,record,player,transport}.cpp -o build/tempo
build/tempo
${WASM_CC:-/opt/emsdk/upstream/bin/clang} --target=wasm32 -nostdlib "${flags[@]}" clock.c demo.c -Wl,--no-entry -Wl,--export={start,step,first,rate,frames,epoch} -o build/clock.wasm
node parity.cjs
arm-none-eabi-gcc --version | head -1
for core in cortex-m0plus cortex-m33; do
  arm-none-eabi-gcc "${flags[@]}" -mcpu="$core" -mthumb -mfloat-abi=soft -ffreestanding -fstack-usage -c clock.c -o "build/$core.o"
  arm-none-eabi-size "build/$core.o"
  cat "build/$core.su"
  test -z "$(arm-none-eabi-nm -u "build/$core.o")"
  arm-none-eabi-objcopy -O binary -j .text "build/$core.o" "build/$core.bin"
  sha256sum "build/$core.bin"
done
sha256sum build/clock.wasm
test -f "$lab/r192/clock.wasm" || bash "$lab/r192/build.sh"
node partition.cjs "$lab"
