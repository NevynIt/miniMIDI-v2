#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
p=${FIRMWARE:-/mnt/data/Firmware}
echo "bb1389e53d94103b15f03c988a85a5b0852ccb631b7923bc925b49ad5bd612d6  $p/R207/SHA256SUMS
9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461  $p/R204/SHA256SUMS" | sha256sum --quiet -c -
for n in 204 207;do (cd "$p/R$n";sha256sum --quiet -c SHA256SUMS);done
w=$(mktemp -d)
trap 'rm -rf "$w"' EXIT
inc=(-I"$p/R207" -I"$p/R204/include")
flags=(-std=c11 -Wall -Wextra -Werror "${inc[@]}")
src=(async215.c "$p/R207/memory.c")
gcc "${flags[@]}" -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all "${src[@]}" check.c -o "$w/check"
"$w/check"
gcc "${flags[@]}" -O2 -DHOST "${src[@]}" trace.c -o "$w/pc"
"$w/pc" > "$w/pc.csv"
/opt/emsdk/upstream/bin/clang --target=wasm32 -Oz -nostdlib -fno-builtin "${flags[@]}" "${src[@]}" trace.c -Wl,--no-entry,--export=replay,--export=rows -o "$w/replay.wasm"
node -e 'const x=new WebAssembly.Instance(new WebAssembly.Module(require("fs").readFileSync(process.argv[1]))).exports;
for(let d=0;d<=24;d++)for(let m=0;m<3;m++){const n=x.replay(d,m);for(let i=0;i<n;i++) console.log(d+","+m+","+new Int32Array(x.memory.buffer,+x.rows+i*32,8).join(","))}' "$w/replay.wasm" > "$w/wasm"
tail -n+2 "$w/pc.csv" | cmp - "$w/wasm"
if [[ ${1:-} == seed ]];then cp "$w/pc.csv" golden.csv;cp "$w/replay.wasm" .;fi
cmp golden.csv "$w/pc.csv"
cmp replay.wasm "$w/replay.wasm"
echo PASS native and WASM 75 scenarios
for unit in "${src[@]}";do gcc "${flags[@]}" -O2 -c "$unit" -o "$w/$(basename "$unit").o"; done
g++ -std=c++17 -Wall -Wextra -Werror -pthread -O2 "${inc[@]}" consumer.cpp "$w/"*.c.o -o "$w/concurrent"
timeout 20 "$w/concurrent"
gcc "${flags[@]}" -O2 "${src[@]}" "$p/R204/runner.c" example.c -o "$w/example"
"$w/example"
sha256sum golden.csv replay.wasm
arm-none-eabi-gcc --version|head -1
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -ffreestanding -fsyntax-only layout.c
 arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -ffreestanding -fstack-usage -c async215.c -o "$w/$cpu.o"
 arm-none-eabi-objdump -dr "$w/$cpu.o" | awk '/^[0-9a-f]+ </{fn=$2} /R_ARM_/{print fn,$NF}'
 (cd "$w";arm-none-eabi-size "$cpu.o";arm-none-eabi-nm -u "$cpu.o";cat "$cpu.su";sha256sum "$cpu.o")
done
