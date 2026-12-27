#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source ./build.sh
diff -u golden.csv "$out/native.csv"
node - "$out/comm.wasm" >"$out/wasm.csv" <<'JS'
const fs=require('fs');
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(process.argv[2]))).exports;
for(const a of fs.readFileSync('actions.txt','utf8').trim().split(/\s+/).map(Number))
 console.log([a,api.step(a),...Array.from({length:10},(_,i)=>api.field(i))].join(','))
JS
diff -u golden.csv "$out/wasm.csv"
echo 'PASS golden C and WASM'
uname -m
grep -m1 'model name' /proc/cpuinfo || true
gcc --version|head -1
arm-none-eabi-gcc --version|head -1
/opt/emsdk/upstream/bin/clang --version|head -1
g++ -std=c++17 -Iinclude -I"$base/include" -Wall -Werror -fsyntax-only -x c++ - <<'CPP'
#include "mm_comm.h"
static_assert(MC_VERSION==1 && sizeof(mc_event)==4);
CPP
for opt in native sanitize; do
 opts=(-Os)
 if [[ $opt == sanitize ]];then opts=(-O1 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie);fi
 gcc "${flags[@]}" -I"$base" "${opts[@]}" -pthread check.c comm.c "$base/runner.c" -o "$out/$opt"
 timeout 20 "$out/$opt"
done
gcc "${flags[@]}" -Os measure.c comm.c -o "$out/measure"
"$out/measure"
for cpu in host cortex-m0plus cortex-m33; do
 prefix=; target=()
 if [[ $cpu != host ]];then prefix=arm-none-eabi-;target=(-mcpu="$cpu" -mthumb -mfloat-abi=soft);fi
 "${prefix}gcc" "${flags[@]}" -Os -ffreestanding -fstack-usage "${target[@]}" -c comm.c -o "$out/$cpu.o"
 test -z "$("${prefix}nm" -u "$out/$cpu.o")"
 "${prefix}size" "$out/$cpu.o"
 cat "$out/$cpu.su"
 "${prefix}objdump" -dr "$out/$cpu.o" >"$out/$cpu.dis"
done
(cd "$out";sha256sum host.o cortex-m*.o comm.wasm demo native)
