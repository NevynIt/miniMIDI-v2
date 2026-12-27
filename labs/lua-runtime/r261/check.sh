#!/bin/bash
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")"
p=${FIRMWARE:-/mnt/data/Firmware}
(cd "$p";sha256sum -c "$OLDPWD/pins";for i in 204 207 209 215 240;do (cd R$i;sha256sum --quiet -c SHA256SUMS);done)
mkdir -p build
archive=lua-5.4.8.tar.gz
if [ ! -e "$archive" ];then archive=../vendor/$archive;fi
echo "4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae  $archive"|sha256sum --quiet -c -
tar xzf "$archive" -C build
l=build/lua-5.4.8/src
flags=(-I"$p/R204/include" -I"$p/R207" -I"$p/R209/include" -I"$p/R215" -I"$p/R240" -I"$l" -std=c11 -O1 -ffunction-sections -fdata-sections)
src=(console261.c demo.c "$p/R207/memory.c" "$p/R215/async215.c" "$p/R209/comm.c" "$p/R240/action.c" "$l"/{lapi,lauxlib,lcode,lctype,ldebug,ldo,ldump,lfunc,lgc,llex,lmem,lobject,lopcodes,lparser,lstate,lstring,ltable,ltm,lundump,lvm,lzio}.c)
gcc "${flags[@]}" -Wall -Wextra -Werror -fsyntax-only console261.c demo.c
gcc "${flags[@]}" -Wl,--gc-sections "${src[@]}" -lm -o build/test
build/test >build/native.csv
/opt/emsdk/upstream/emscripten/emcc "${flags[@]}" "${src[@]}" -Oz -UNDEBUG -sASSERTIONS=1 -sSINGLE_FILE=1 -sMODULARIZE=1 -sEXPORT_NAME=Console261 -sEXPORTED_RUNTIME_METHODS=UTF8ToString -sSTACK_SIZE=262144 -sFILESYSTEM=0 -o build/console.js
node parity.cjs >build/wasm.csv
diff golden.csv build/native.csv
diff golden.csv build/wasm.csv
echo 'PASS ten native and WASM cases'
gcc "${flags[@]}" -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie "${src[@]}" -lm -o build/safe
ASAN_OPTIONS=detect_leaks=1 build/safe >build/safe.csv
diff golden.csv build/safe.csv
echo 'PASS sanitizers'
for cpu in cortex-m0plus cortex-m33; do
 mkdir -p build/$cpu
 for f in console261.c "${src[@]:6}";do
 arm-none-eabi-gcc "${flags[@]}" -Os -mcpu=$cpu -mthumb -fstack-usage -ffreestanding -c "$f" -o "build/$cpu/$(basename "$f" .c).o"
 done
 arm-none-eabi-ar rcsD build/$cpu.a build/$cpu/*.o
 arm-none-eabi-ld -r --gc-sections -u i11_step -u i11_attach -u i11_feedback -u i11_detach build/$cpu/*.o -o build/$cpu.o
 arm-none-eabi-size build/$cpu/{console261,lvm}.o build/$cpu.o
 cat build/$cpu/console261.su
 arm-none-eabi-nm -u build/$cpu.o|awk '{print $NF}'|xargs
 sha256sum build/$cpu.o build/$cpu.a
done
sha256sum build/console.js golden.csv
python3 pack.py
