#!/bin/bash
set -eu
cd "$(dirname "$0")"
p=${R204:-/mnt/data/Firmware/R204}
(cd "$p"; echo '9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461  SHA256SUMS'|sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
b=$(mktemp -d)
trap 'rm -rf "$b"' EXIT
flags=(-I"$p/include" -std=c11 -Wall -Wextra -Werror)
gcc "${flags[@]}" -O2 memory.c trace.c -o "$b/native"
"$b/native" > "$b/trace"
diff -u golden.csv "$b/trace"
gcc "${flags[@]}" -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all -pthread memory.c check.c "$p/runner.c" -o "$b/test"
"$b/test"
gcc "${flags[@]}" -O2 -c memory.c -o "$b/m.o"
g++ -std=c++17 -O2 -I"$p/include" -pthread consumer.cpp "$b/m.o" -o "$b/consumer"
timeout 15 "$b/consumer"
echo PASS C++ concurrent reader across 10000 publications
if [[ ${1:-} == pc ]]; then exit; fi
/opt/emsdk/upstream/bin/clang --target=wasm32 -Oz -nostdlib -fno-builtin "${flags[@]}" memory.c trace.c -Wl,--no-entry,--export=replay,--export=rows -o "$b/m.wasm"
node -e 'const m=new WebAssembly.Instance(new WebAssembly.Module(require("fs").readFileSync(process.argv[1]))).exports;
if(m.replay())process.exit(1);for(let i=0;i<10;i++)console.log(new Int32Array(m.memory.buffer,+m.rows+i*36,9).join(","))' "$b/m.wasm" > "$b/wasm"
diff -u golden.csv "$b/wasm"
echo PASS native and WASM
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -mcpu=$cpu -mthumb -Os -ffreestanding -fstack-usage -c memory.c -o "$b/$cpu.o"
 (cd "$b"; arm-none-eabi-size "$cpu.o"; arm-none-eabi-nm -u "$cpu.o"; cat "$cpu.su"; sha256sum "$cpu.o")
done
