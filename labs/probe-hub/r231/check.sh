#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
p=/mnt/data/Firmware
(cd "$p";sha256sum --quiet -c "$OLDPWD/pins";for i in 204 207 208;do (cd R$i; sha256sum --quiet -c SHA256SUMS);done)
o=$(mktemp -d)
trap 'rm -r "$o"' EXIT
flags=(-I"$p/R204/include" -I"$p/R207" -I"$p/R208" -std=c11 -Wall -Wextra -Werror -pedantic -Os)
src=(meter.c "$p/R207/memory.c" demo.c)
python3 oracle.py
gcc "${flags[@]}" -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -DNATIVE "${src[@]}" -o "$o/demo"
"$o/demo" >"$o/native"
diff -u golden.csv "$o/native"
/opt/emsdk/upstream/bin/clang "${flags[@]}" --target=wasm32 -Oz -fno-builtin -nostdlib "${src[@]}" -Wl,--no-entry,--export=start,--export=block,--export=work,--export=sample,--export=readout,--export=power,--strip-all -o "$o/meter.wasm"
node - "$o/meter.wasm" >"$o/wasm" <<'JS'
const fs=require('fs'),w=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(process.argv[2]))).exports;
for(let t=0;t<6;t++){
 if(!w.start(t))throw Error('init');
 for(let i=0;i<4;i++){
  if(w.block())throw Error('capture');
  console.log([t,i,...[0,1,2].map(w.readout),...Array.from({length:32},(_,j)=>w.sample(i*32+j))].join(','));
 }
 for(let i=1;i<=520;i++){
  if(w.work()!==(i===520?3:2)||w.readout(4)*128+w.readout(5)!==16*i||w.block()!==1)throw Error('slice');
 }
 console.log([t,4,...Array.from({length:65},(_,j)=>w.power(j)>>>0)].join(','));
}
JS
diff -u golden.csv "$o/wasm"
echo 'Native and WASM match independent PCM, peak, RMS, rails, 390 bins and 3120 RR slices'
gcc "${flags[@]}" -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie meter.c "$p/R207/memory.c" test.c -o "$o/test"
"$o/test"
arm-none-eabi-gcc --version|head -1
for cpu in cortex-m0plus cortex-m33;do
 opts=(-mcpu="$cpu" -mthumb -mfloat-abi=soft -ffunction-sections -fdata-sections -fstack-usage -ffreestanding -fno-jump-tables)
 for f in "${src[@]}";do
  arm-none-eabi-gcc "${flags[@]}" "${opts[@]}" -c "$f" -o "$o/$(basename "$f").o"
 done
 elf=$o/$cpu.elf
 arm-none-eabi-gcc "${opts[@]}" -nostdlib -Wl,--gc-sections,-Ttext=0x20000000,-e,start,-u,block,-u,work,-u,readout,-u,sample,-u,power,-u,meter_rearm "$o/"*.o -o "$elf"
 test -z "$(arm-none-eabi-nm -u "$elf")"
 arm-none-eabi-size "$elf"|sed "s|$o/||g"
 arm-none-eabi-nm -S "$elf"|grep -E ' (m|s|level|wave|meter_.*)$'
 cat "$o/meter.c.su"
 arm-none-eabi-objcopy -O binary "$elf" "$o/code"
 sha256sum "$o/code"|cut -d' ' -f1
 PYTHONPATH=/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools python3 -B arm.py "$cpu" "$elf" "$o/code"
done
if [[ ${1:-} == --publish ]];then python3 embed.py "$o/meter.wasm";fi
