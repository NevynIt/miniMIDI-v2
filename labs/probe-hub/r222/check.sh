#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
p=/mnt/data/Firmware/R211
(cd "$p"; echo 'b1dc88fda118261ca8e69be07c8897d8829e158f6156b4437f669b9a6e3620c9  SHA256SUMS'|sha256sum --quiet -c -; sha256sum --quiet -c SHA256SUMS)
o=$(mktemp -d)
trap 'rm -r "$o"' EXIT
flags=(-I"$p" -std=c11 -Wall -Wextra -Werror -pedantic -Os)
src=(oled.c "$p/pixel.c" demo.c)
gcc "${flags[@]}" -DNATIVE "${src[@]}" -o "$o/demo"
"$o/demo" >"$o/native"
/opt/emsdk/upstream/bin/clang "${flags[@]}" -Oz --target=wasm32 -fno-builtin -nostdlib "${src[@]}" -Wl,--no-entry,--export=reset,--export=select_frame,--export=tick,--export=info,--export=pixels,--strip-all -o "$o/oled.wasm"
node - "$o/oled.wasm" >"$o/wasm" <<'JS'
const fs=require('fs');
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(process.argv[2]))).exports;
if(api.reset())throw Error('reset');
for(let i=0;i<4;i++){
 if(api.select_frame(i))throw Error('line');
 for(let k=0;k<33;k++){
 const r=api.tick();
 console.log([i,k,r,...[0,1,2,3].map(api.info),Buffer.from(api.memory.buffer,api.pixels(0),1024).toString('hex')].join(','));
 if(r===5)break;
 }
}
JS
cmp "$o/native" "$o/wasm"
python3 gold.py "$o/native"
gcc "${flags[@]}" -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie oled.c "$p/pixel.c" test.c -o "$o/test"
"$o/test"
arm-none-eabi-gcc --version|head -1
for cpu in cortex-m0plus cortex-m33; do
 opts=(-mcpu="$cpu" -mthumb -mfloat-abi=soft -ffunction-sections -fdata-sections -fstack-usage)
 for file in oled.c "$p/pixel.c"; do
  arm-none-eabi-gcc "${flags[@]}" "${opts[@]}" -c "$file" -o "$o/$(basename "$file" .c).o"
 done
 echo '#include "oled.h"'$'\n_Static_assert(sizeof(oled)==404,"layout");' | arm-none-eabi-gcc "${flags[@]}" -mthumb -mcpu="$cpu" -mfloat-abi=soft -x c -fsyntax-only -
 arm-none-eabi-gcc "${opts[@]}" -nostartfiles -Wl,--gc-sections,-Ttext=0x20000000,-e,oled_init,-u,oled_line,-u,oled_step "$o/oled.o" "$o/pixel.o" -o "$o/$cpu.elf"
 test -z "$(arm-none-eabi-nm -u "$o/$cpu.elf")"
 arm-none-eabi-size "$o/$cpu.elf"|sed "s|$o/||g"
 arm-none-eabi-nm "$o/$cpu.elf"|grep ' T ' |grep -v ' __' || :
 sed 's|.*/||' "$o/"*.su
 arm-none-eabi-objcopy -O binary "$o/$cpu.elf" "$o/code"
 sha256sum "$o/code"|cut -d' ' -f1
 PYTHONPATH=/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools python3 -B arm.py "$cpu" "$o/$cpu.elf" "$o/code"
done
if [[ ${1:-} == --publish ]]; then python3 embed.py "$o/oled.wasm"; fi
