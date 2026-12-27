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
echo "52daf4a9d81d757dc78581627a58c75396b139536f6417028659b648f405c290  $p/R215/SHA256SUMS"|sha256sum --quiet -c -
(cd "$p/R215";sha256sum --quiet -c SHA256SUMS)
flags+=(-I"$p/R215")
echo "17f76f1cd78594cdacc0961fc4b392c6f0ac8225679b5801f8202a9e003b19f2  $p/R238/SHA256SUMS"|sha256sum --quiet -c -
(cd "$p/R238";sha256sum --quiet -c SHA256SUMS)
flags+=(-I"$p/R238")
src=(stream269.c "$p/R238/storage238.c" "$p/R215/async215.c" "$p/R207/memory.c")
gcc "${flags[@]}" -O2 -DHOST "${src[@]}" trace.c -o "$w/pc"
"$w/pc" > "$w/pc.csv"
/opt/emsdk/upstream/bin/clang --target=wasm32 -Oz -nostdlib -fno-builtin "${flags[@]}" "${src[@]}" trace.c -Wl,--no-entry,--export=replay,--export=rows -o "$w/replay.wasm"
node -e 'const x=new WebAssembly.Instance(new WebAssembly.Module(require("fs").readFileSync(process.argv[1]))).exports;
for(let m=0;m<3;m++)for(const g of [0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,90,120])for(const d of [0,8,32])for(let c=32;c<=256;c+=16){
const n=x.replay(c,g,d,m);let hash=2166136261;for(const k of new Int32Array(x.memory.buffer,+x.rows,3584))hash=Math.imul(hash^k,16777619)>>>0;
console.log([m,g,d,c,n,hash].join(","))}' "$w/replay.wasm" > "$w/wasm"
tail -n+2 "$w/pc.csv" | cmp - "$w/wasm"
if [[ ${1:-} == seed ]];then cp "$w/pc.csv" golden.csv;cp "$w/replay.wasm" .;fi
cmp golden.csv "$w/pc.csv"
cmp replay.wasm "$w/replay.wasm"
echo PASS native and WASM 8640 scenarios
sha256sum golden.csv replay.wasm
echo "5f90b221afb3938d47abe825fc1fef20d58df5a782cbe21203af6f52541d240f  $p/R238/Wood.wav"|sha256sum --quiet -c -
gcc "${flags[@]}" -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all "${src[@]}" check.c "$p/R204/runner.c" -o "$w/check"
(cd "$p/R238"; "$w/check")
arm-none-eabi-gcc --version | head -1
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -ffreestanding -fstack-usage -c stream269.c -o "$w/$cpu.o"
 echo 'unsigned char stream_bytes[sizeof(p24)];' | arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -ffreestanding -include stream269.h -xc -c - -o "$w/layout.o"
 arm-none-eabi-nm --radix=d -S "$w/layout.o"|grep stream_bytes
 arm-none-eabi-objdump -dr "$w/$cpu.o" | awk '/^[0-9a-f]+ </{fn=$2} /R_ARM_/{print fn,$NF}'
 (cd "$w";arm-none-eabi-size "$cpu.o";arm-none-eabi-nm -u "$cpu.o";cat "$cpu.su";sha256sum "$cpu.o")
done
python3 limits.py
