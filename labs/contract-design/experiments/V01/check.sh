#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
stop=/workspace/miniMIDI-v2/labs/orchestration/rounds/CONTRACT-DESIGN-STOP
test ! -e "$stop"
python3 prepare.py
export PATH=/opt/emsdk/upstream/emscripten:/opt/emsdk/upstream/bin:$PATH
flags=(-Ibuild -Wall -Wextra -Werror -Os -ffunction-sections -fdata-sections)
cpp=(-std=c++17 -fno-exceptions -fno-rtti)
echo '#include "D01/final/contract.hpp"'|g++ "${flags[@]}" "${cpp[@]}" -x c++ -fsyntax-only -
gcc "${flags[@]}" -c build/memory.c -o build/m.o
emcc "${flags[@]}" -c build/memory.c -o build/w.o
for m in 0 1 2 3;do
 mode=(-DMODE=$m); if [[ $m == 3 ]];then mode=(-DMODE=2 -DLEAN);fi
 test ! -e "$stop"
 g++ "${flags[@]}" "${cpp[@]}" "${mode[@]}" test.cpp build/m.o -pthread -o build/test
 build/test >build/native
 diff -u build/golden.csv build/native
 em++ "${flags[@]}" "${cpp[@]}" "${mode[@]}" test.cpp build/w.o -sENVIRONMENT=node -sWASM_ASYNC_COMPILATION=0 -o build/test.js
 node build/test.js >build/js
 diff -u build/golden.csv build/js
 echo "PASS native + WASM mode $m"
done
sdk=${ATOMIC_OBJECT:-../../../audio-buffers/build/r67/pico/CMakeFiles/release.dir/opt/pico-sdk/src/rp2_common/pico_atomic/atomic.c.o}
sha256sum "$sdk"|cut -d' ' -f1
for cpu in cortex-m0plus cortex-m33;do
 test ! -e "$stop"
 arm=(-mthumb -mcpu=$cpu -ffreestanding)
 arm-none-eabi-gcc "${flags[@]}" "${arm[@]}" -c build/memory.c -o build/arm.o
 extra=()
 if [[ $cpu == cortex-m0plus ]];then extra=("$sdk");fi
 for m in 0 1 2 3;do
  out=build/$cpu-$m
  mode=(-DMODE=$m); if [[ $m == 3 ]];then mode=(-DMODE=2 -DLEAN);fi
  arm-none-eabi-g++ "${flags[@]}" "${arm[@]}" "${cpp[@]}" "${mode[@]}" -c path.cpp -o "$out.o"
  arm-none-eabi-g++ "${arm[@]}" -nostdlib -Wl,--gc-sections,-e,job,-Ttext=0x20000000 "$out.o" build/arm.o "${extra[@]}" -lc_nano -o "$out.elf"
  arm-none-eabi-size "$out.elf"
  arm-none-eabi-nm -S "$out.elf"|grep -E 'atomic|job|memset'
  arm-none-eabi-objdump -d "$out.o"|grep -A1 '<meta>:'
 done
done
