#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=${FIRMWARE:-/mnt/data/Firmware}
verify(){
 (cd "$d/$1"; echo "$2  SHA256SUMS" | sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
}
verify R204 9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461
verify R206 6849d411e40e521fcea0dede41b74fd95253404cb6b25ccfae2bf0a52dd968c6
verify R207 bb1389e53d94103b15f03c988a85a5b0852ccb631b7923bc925b49ad5bd612d6
b=$(mktemp -d)
trap 'rm -rf "$b"' EXIT
inc=(-I"$d/R204/include" -I"$d/R206" -I"$d/R207")
flags=("${inc[@]}" -std=c11 -Wall -Wextra -Werror)
src=(binding.c "$d/R207/memory.c" "$d/R206/clock.c")
for f in test trace;do
 gcc "${flags[@]}" -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all "${src[@]}" "$f.c" -o "$b/$f"
done
"$b/test"
"$b/trace" > "$b/native"
diff -u golden.csv "$b/native"
echo 'PASS native ASan/UBSan 4953 blocks'
/opt/emsdk/upstream/bin/clang --target=wasm32 -Oz -nostdlib -fno-builtin "${flags[@]}" binding.c trace.c "$d/R207/memory.c" "$d/R206/clock.c" -Wl,--no-entry,--export=replay,--export=rows -o "$b/demo.wasm"
node -e 'const w=new WebAssembly.Instance(new WebAssembly.Module(require("fs").readFileSync(process.argv[1]))).exports;
if(w.replay())process.exit(1);for(let i=0;i<21;i++)console.log(new Int32Array(w.memory.buffer,+w.rows+i*44,11).join(","))' "$b/demo.wasm" > "$b/wasm"
diff -u golden.csv "$b/wasm"
sed "s|@@|$(base64 -w0 "$b/demo.wasm")|" page.in > "$b/index.html"
if [[ ${1:-} == refresh ]];then cp "$b/index.html" index.html;fi
cmp index.html "$b/index.html"
echo 'PASS WASM golden and embedded page'
(cd "$b"; sha256sum demo.wasm)
arm-none-eabi-gcc --version|head -1
for cpu in cortex-m0plus cortex-m33; do
 echo "$cpu"
 for f in "${src[@]}";do
  arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -ffreestanding -fstack-usage -c "$f" -o "$b/$(basename "$f" .c).o"
 done
 echo '#include "binding.h"
 char plan[sizeof(l01_plan)],engine[sizeof(l01_engine)],snapshot[sizeof(l01_snapshot)],view[sizeof(l01_view)],graph[sizeof(l01_graph)];' | arm-none-eabi-gcc -I. "${flags[@]}" -mcpu="$cpu" -mthumb -x c -c -o "$b/layout.o" -
 (cd "$b"; arm-none-eabi-size binding.o; arm-none-eabi-nm -u binding.o; arm-none-eabi-nm -S -t d layout.o; cat binding.su; grep -E 'mm_reader|mm_release|mm_input|:take$' memory.su; sha256sum binding.o; arm-none-eabi-ld -r binding.o memory.o clock.o -o combined.o; arm-none-eabi-nm -u combined.o)
done
