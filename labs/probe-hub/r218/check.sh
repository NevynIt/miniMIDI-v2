#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
base=/mnt/data/Firmware
a=$base/R204
b=$base/R209
check(){
 (cd "$1"; echo "$2  SHA256SUMS"|sha256sum -c --quiet -; sha256sum --quiet -c SHA256SUMS)
}
check "$a" 9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461
check "$b" 90e7c2749672c06669b2d4d40a0deae0ae53a61e2b95a0cdab3a4238fb91270b
out=$(mktemp -d)
trap 'rm -r "$out"' EXIT
flags=(-I"$a/include" -I"$a" -I"$b/include" -std=c11 -Wall -Wextra -Werror -pedantic -Os)
src=(diag.c "$b/comm.c" "$a/examples/pb.c")
gcc "${flags[@]}" -DNATIVE "${src[@]}" demo.c -o "$out/demo"
"$out/demo" <actions.txt >"$out/native"
diff -u golden.csv "$out/native"
/opt/emsdk/upstream/bin/clang "${flags[@]}" --target=wasm32 -fno-builtin -nostdlib "${src[@]}" demo.c -Wl,--no-entry,--export=field,--export=step,--strip-all -o "$out/diag.wasm"
node - "$out/diag.wasm" >"$out/wasm" <<'JS'
const fs=require('fs');
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(process.argv[2]))).exports;
for(const a of fs.readFileSync('actions.txt','utf8').trim().split(/\s+/).map(Number)){
 api.step(a);console.log([a,...Array.from({length:14},(_,i)=>api.field(i)>>>0)].join(','))
}
JS
diff -u golden.csv "$out/wasm"
echo 'Golden native and WASM match'
gcc "${flags[@]}" -pthread -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie "${src[@]}" "$a/runner.c" "$a/examples/call.c" "$a/examples/rr.c" test.c -o "$out/test"
"$out/test"
arm-none-eabi-gcc --version|head -1
for cpu in cortex-m0plus cortex-m33; do
 for file in diag.c "$b/comm.c"; do
  obj=$out/$cpu-$(basename "$file" .c).o
  arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -mfloat-abi=soft -ffreestanding -fstack-usage -ffunction-sections -c "$file" -o "$obj"
 done
 elf=$out/$cpu.elf
 arm-none-eabi-ld --gc-sections -Ttext 0x20000000 -e diag_log -u diag_step -u diag_irq -u mc_reset "$out/$cpu-diag.o" "$out/$cpu-comm.o" -o "$elf"
 test -z "$(arm-none-eabi-nm -u "$elf")"
 arm-none-eabi-size "$elf"|sed "s|$out/||g"
 arm-none-eabi-objcopy -O binary "$elf" "$out/code"
 sha256sum "$out/code"|cut -d' ' -f1
 PYTHONPATH=/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools python3 -B arm.py "$cpu" "$elf" "$out/code"
 arm-none-eabi-nm -S "$elf"|grep ' T '
 grep -hE 'diag_|count\s|le\s|reserve\s|commit\s|copy_frame|mc_(put|get)_bytes|live\s' "$out/$cpu-"*.su|sed 's|.*/||'
done
if [[ ${1:-} == --publish ]]; then python3 embed.py "$out/diag.wasm"; fi
