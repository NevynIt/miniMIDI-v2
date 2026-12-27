set -euo pipefail
source ./build.sh
diff -u golden.csv build/native.csv
node - >build/wasm.csv <<'JS'
const fs=require('fs'),api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/tree.wasm'))).exports
for(const a of fs.readFileSync('actions.txt','utf8').trim().split(/\s+/).map(Number))
 console.log([a,api.step(a),...Array.from({length:15},(_,i)=>api.field(i))].join(','))
JS
diff -u golden.csv build/wasm.csv
cmp tree217.wasm build/tree.wasm
gcc "${flags[@]}" -Os -fsanitize=address,undefined -no-pie registry.c check.c -o build/check
build/check
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -fstack-usage -c registry.c -o build/$cpu.o
 arm-none-eabi-size build/$cpu.o
 cat build/$cpu.su
done
echo 'Native and WASM match golden.csv'
