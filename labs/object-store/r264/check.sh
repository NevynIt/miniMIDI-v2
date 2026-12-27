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
src=(vfs264.c "$p/R238/storage238.c" "$p/R215/async215.c" "$p/R207/memory.c")
gcc "${flags[@]}" -O2 -DHOST "${src[@]}" trace.c -o "$w/pc"
"$w/pc" > "$w/pc.csv"
/opt/emsdk/upstream/bin/clang --target=wasm32 -Oz -nostdlib -fno-builtin "${flags[@]}" "${src[@]}" trace.c -Wl,--no-entry,--export=replay,--export=rows -o "$w/replay.wasm"
node -e 'const x=new WebAssembly.Instance(new WebAssembly.Module(require("fs").readFileSync(process.argv[1]))).exports;
for(let d=0;d<=30;d++)for(let m=0;m<4;m++){const n=x.replay(d,m);for(let i=0;i<n;i++) console.log(d+","+m+","+new Int32Array(x.memory.buffer,+x.rows+i*32,8).join(","))}' "$w/replay.wasm" > "$w/wasm"
tail -n+2 "$w/pc.csv" | cmp - "$w/wasm"
if [[ ${1:-} == seed ]];then cp "$w/pc.csv" golden.csv;cp "$w/replay.wasm" .;fi
cmp golden.csv "$w/pc.csv"
cmp replay.wasm "$w/replay.wasm"
echo PASS native and WASM 124 scenarios
sha256sum golden.csv replay.wasm
echo "5f90b221afb3938d47abe825fc1fef20d58df5a782cbe21203af6f52541d240f  $p/R238/Wood.wav"|sha256sum --quiet -c -
gcc "${flags[@]}" -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all "${src[@]}" check.c "$p/R204/runner.c" -o "$w/check"
(cd "$p/R238"; "$w/check")
m=${R161:-/mnt/data/miniMIDI-parity/R161}
(cd "$m";sha256sum --quiet -c - <<'PIN'
76b9abf3c3dc89ef25f3a8b28107aa72c191d90aac894728efaebba0631c78d6  runtime/project.hpp
cec93eaec5da0ca33627789623c6a6551b21d38463daf205d324d459fdb87a75  runtime/crc161.hpp
a07f5e09e91b86c5a1d7a45f3d951741f57a1690bb4073ad7835b4987d3ecf29  fixtures/Night.mmp
PIN
)
for unit in "${src[@]}";do gcc "${flags[@]}" -O2 -c "$unit" -o "$w/$(basename "$unit").o"; done
g++ -std=c++17 -Wall -Wextra -Werror -O2 "${inc[@]}" -I"$p/R215" -I"$p/R238" -I"$m/runtime" example.cpp "$w/"*.c.o -o "$w/example"
(cd "$m";"$w/example")
arm-none-eabi-gcc --version | head -1
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -fno-jump-tables -ffreestanding -fstack-usage -c vfs264.c -o "$w/$cpu.o"
 echo 'unsigned char volume_bytes[sizeof(vf_volume)];' | arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -fno-jump-tables -ffreestanding -include vfs264.h -xc -c - -o "$w/layout.o"
 arm-none-eabi-nm --radix=d -S "$w/layout.o"|grep volume_bytes
 arm-none-eabi-objdump -dr "$w/$cpu.o" | awk '/^[0-9a-f]+ </{fn=$2} /R_ARM_/{print fn,$NF}'
 (cd "$w";arm-none-eabi-size "$cpu.o";arm-none-eabi-nm -u "$cpu.o";cat "$cpu.su";sha256sum "$cpu.o")
done
