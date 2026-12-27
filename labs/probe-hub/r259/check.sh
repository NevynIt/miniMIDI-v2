#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
p=/mnt/data/Firmware
(cd "$p";sha256sum --quiet -c "$OLDPWD/pins";for i in 204 207 210 211 215 240; do (cd R$i; sha256sum --quiet -c SHA256SUMS);done)
out=$(mktemp -d)
trap 'rm -r "$out"' EXIT
flags=(-I"$p/R204/include" -I"$p/R207" -I"$p/R210/include" -I"$p/R211" -I"$p/R215" -I"$p/R240" -Wall -Wextra -Werror -Os)
src=("$p/R207/memory.c" "$p/R210/control.c" "$p/R211/pixel.c" "$p/R215/async215.c" "$p/R240/action.c" runtime.c)
for mode in native wasm;do
 cc=gcc; cxx=g++; opts=(-fsanitize=address,undefined -fno-sanitize-recover=all -DNATIVE); link=(-no-pie)
 if [[ $mode == wasm ]];then
 cc=/opt/emsdk/upstream/bin/clang;cxx=$cc++;
 opts=(--target=wasm32 -Oz -fno-builtin); link=(-nostdlib -Wl,--no-entry,--export=start,--export=sample,--export=apply_one,--export=advance,--export=paint,--export=field,--strip-all)
 fi
 mkdir "$out/$mode"
 for f in "${src[@]}";do
 "$cc" -std=c11 "${flags[@]}" "${opts[@]}" -c "$f" -o "$out/$mode/$(basename "$f").o"
 done
 "$cxx" -std=c++17 -fno-exceptions -fno-rtti "${flags[@]}" "${opts[@]}" "${link[@]}" hat.cpp demo.cpp "$out/$mode/"*.o -o "$out/$mode.bin"
done
"$out/native.bin" <actions.txt >"$out/native.csv" 2>"$out/native.raw"
node - "$out" <<'JS'
const fs=require('fs'),o=process.argv[2];
const w=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(o+'/wasm.bin'))).exports;
if(!w.start())throw Error('start');
for(const a of fs.readFileSync('actions.txt','utf8').trim().split(/\s+/).map(Number)){
 const rc=a===256?w.apply_one():a===257?(w.advance(),0):w.sample(a);
 const addr=w.paint();if(!addr)throw Error('paint');
 fs.appendFileSync(o+'/wasm.raw',Buffer.from(w.memory.buffer,addr,115200));
 fs.appendFileSync(o+'/wasm.csv',[a,rc,...Array.from({length:12},(_,i)=>w.field(i)>>>0)].join(',')+'\n');
}
JS
cmp "$out/native.raw" "$out/wasm.raw"
cmp "$out/native.csv" "$out/wasm.csv"
python3 oracle.py "$out" "${1:-}"
g++ -std=c++17 "${flags[@]}" -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie hat.cpp test.cpp "$out/native/"*.o -o "$out/test"
"$out/test"
arm-none-eabi-gcc --version|head -1
for cpu in cortex-m0plus cortex-m33;do
 opts=(-mcpu="$cpu" -mthumb -mfloat-abi=soft -ffunction-sections -fdata-sections -fstack-usage)
 for f in "${src[@]}";do
  arm-none-eabi-gcc "${flags[@]}" "${opts[@]}" -std=c11 -c "$f" -o "$out/$(basename "$f").o"
 done
 for f in hat.cpp demo.cpp;do
  arm-none-eabi-g++ -std=c++17 "${flags[@]}" "${opts[@]}" -fno-exceptions -fno-rtti -c "$f" -o "$out/$f.o"
 done
 elf=$out/$cpu.elf
 arm-none-eabi-gcc "${opts[@]}" -nostartfiles -Wl,--gc-sections,-Ttext=0x20000000,-e,start,-u,sample,-u,apply_one,-u,advance,-u,paint,-u,field "$out/"*.o -o "$elf"
 test -z "$(arm-none-eabi-nm -u "$elf")"
 arm-none-eabi-size "$elf"|sed "s|$out/||g"
 arm-none-eabi-nm -S "$elf"|grep -E ' (_ZL1c|_ZL3lcd|_ZL3ram|_ZL3hub)$'
 cat "$out/hat.cpp.su"
 arm-none-eabi-objcopy -O binary "$elf" "$out/code"
 sha256sum "$out/code"|cut -d' ' -f1
 PYTHONPATH=/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools python3 -B arm.py "$cpu" "$elf" "$out/code"
done
if [[ ${1:-} == --publish ]];then python3 embed.py "$out/wasm.bin";fi
