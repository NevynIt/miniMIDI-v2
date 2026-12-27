set -euo pipefail
cd "$(dirname "$0")"
export R204=${R204:-/mnt/data/Firmware/R204}
(cd "$R204"; grep -q 1ce55d19b1374744b0a157f0f4a245b5cda60c47 REVISION; echo '0f545690869586da18eb904e82b879a35cf7a459ad15b88220b08e6ff4cc17ef  include/fw.h' |sha256sum --quiet -c -; sha256sum --quiet -c SHA256SUMS)
mkdir -p build
flags=(-I"$R204/include" -std=c11 -Wall -Wextra -Werror -Os boot205.c fake.c)
gcc "${flags[@]}" -DNATIVE -fsanitize=address,undefined -no-pie -o build/native
build/native <actions.txt >build/native.txt
/opt/emsdk/upstream/bin/clang "${flags[@]}" --target=wasm32 -nostdlib -fno-builtin -Wl,--no-entry,--export=reset,--export=feed,--export=field,--strip-all -o build/boot.wasm
node - <<'JS' >build/wasm.txt
const fs=require('fs'),api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/boot.wasm'))).exports
const bytes=Buffer.from(api.memory.buffer)
for(const line of fs.readFileSync('actions.txt','utf8').trimEnd().split('\n')){
 let p=0
 if(line.startsWith('@'))p=api.reset(...line.slice(1).split(' ').map(Number))
 else for(const c of Buffer.from(line+'\n'))p=api.feed(c)||p
 console.log((p?bytes.toString('utf8',p,bytes.indexOf(0,p)):'-')+'|'+[0,1,2,3,4].map(api.field).join(','))
}
JS
diff -u golden.txt build/native.txt
diff -u golden.txt build/wasm.txt
test -f build/boot.wasm
cmp boot205.wasm build/boot.wasm
wc -l golden.txt
sha256sum boot205.wasm
bash stock.sh
