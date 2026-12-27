set -euo pipefail
cd "$(dirname "$0")"
base=${BASE:-/mnt/data/Firmware}
(cd "$base";sha256sum --quiet -c -)<pins
for n in 205 210 211;do (cd "$base/R$n";sha256sum --quiet -c SHA256SUMS);done
mkdir -p build
flags=(-I"$base"/R{205,210/include,211} -std=c11 -Os -Wall -Wextra -Werror)
src=(bios.c demo.c "$base"/{R205/boot205,R210/control,R211/pixel}.c)
gcc "${flags[@]}" -DNATIVE -fsanitize=address,undefined -no-pie "${src[@]}" -o build/native
build/native <actions.txt >build/native.txt
/opt/emsdk/upstream/bin/clang "${flags[@]}" -mbulk-memory --target=wasm32 -nostdlib -fno-builtin "${src[@]}" -Wl,--no-entry,--export=step,--export=field,--strip-all -o build/bios.wasm
head -1 build/native.txt
tail -n +2 build/native.txt |diff -u golden.txt -
cmp build/bios.wasm bios216.wasm
node - <<'JS' >build/wasm.txt
const fs=require('fs'),api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('bios216.wasm'))).exports
const bytes=Buffer.from(api.memory.buffer)
for(const a of fs.readFileSync('actions.txt','utf8').trim().split(/\s+/).map(Number)){
 const p=api.step(a)
 console.log([a,bytes.toString('utf8',p,bytes.indexOf(0,p)),...Array.from({length:8},(_,i)=>api.field(i))].join('|'))
}
JS
diff -u golden.txt build/wasm.txt
wc -l golden.txt
sha256sum bios216.wasm
for cpu in cortex-m0plus cortex-m33;do
 arm-none-eabi-gcc "${flags[@]}" -ffreestanding -mthumb -mcpu="$cpu" -fstack-usage -c bios.c -o build/$cpu.o
 arm-none-eabi-size build/$cpu.o
 cat build/$cpu.su
done
