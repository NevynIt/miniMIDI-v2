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
echo "269304dc81068b94da0752f7a48bc197dab19bde079898a06f8b870cfbb3f440  $p/R264/SHA256SUMS
52b0603abaec71058516549872d087623c1d1b2d4cfa01765596175782ddc7a2  $p/R240/SHA256SUMS"|sha256sum --quiet -c -
for n in 240 264;do (cd "$p/R$n";sha256sum --quiet -c SHA256SUMS);done
flags+=(-I"$p/R264" -I"$p/R240")
src=(project273.c "$p/R240/action.c" "$p/R264/vfs264.c" "$p/R238/storage238.c" "$p/R215/async215.c" "$p/R207/memory.c")
gcc "${flags[@]}" -O2 -DHOST "${src[@]}" trace.c -o "$w/pc"
"$w/pc" > "$w/pc.csv"
/opt/emsdk/upstream/bin/clang --target=wasm32 -Oz -nostdlib -fno-builtin "${flags[@]}" "${src[@]}" trace.c -Wl,--no-entry,--export=replay,--export=rows -o "$w/replay.wasm"
node -e 'const x=new WebAssembly.Instance(new WebAssembly.Module(require("fs").readFileSync(process.argv[1]))).exports;
for(let m=0;m<3;m++){const n=x.replay(m);for(let i=0;i<n;i++) console.log(m+","+new Int32Array(x.memory.buffer,+x.rows+i*32,8).join(","))}' "$w/replay.wasm" > "$w/wasm"
tail -n+2 "$w/pc.csv" | cmp - "$w/wasm"
if [[ ${1:-} == seed ]];then cp "$w/pc.csv" golden.csv;cp "$w/replay.wasm" .;fi
cmp golden.csv "$w/pc.csv"
cmp replay.wasm "$w/replay.wasm"
echo PASS native and WASM 3 restart traces
sha256sum golden.csv replay.wasm
gcc "${flags[@]}" -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all "${src[@]}" check.c -o "$w/check"
"$w/check"
arm-none-eabi-gcc --version | head -1
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -fno-jump-tables -ffreestanding -fstack-usage -c project273.c -o "$w/$cpu.o"
 echo 'unsigned char service_bytes[sizeof(l08_service)];' | arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -fno-jump-tables -ffreestanding -include project273.h -xc -c - -o "$w/layout.o"
 arm-none-eabi-nm --radix=d -S "$w/layout.o"|grep service_bytes
 arm-none-eabi-objdump -dr "$w/$cpu.o" | awk '/^[0-9a-f]+ </{fn=$2} /R_ARM_/{print fn,$NF}'
 (cd "$w";arm-none-eabi-size "$cpu.o";arm-none-eabi-nm -u "$cpu.o";cat "$cpu.su";sha256sum "$cpu.o")
done
