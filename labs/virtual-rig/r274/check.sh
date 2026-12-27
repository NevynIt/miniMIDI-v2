#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
base=${BASE:-/mnt/data/Firmware}
(cd "$base"; sha256sum -c "$OLDPWD/pins"; for n in 204 207 212 213 234 236 253 270;do (cd R$n;sha256sum --quiet -c SHA256SUMS);done)
cmp "$base"/R{212,253}/compiler.mjs
mkdir -p build
flags=(-O2 -Wall -Wextra -Werror -DHOST236 -I"$base/R204/include" -I"$base/R207" -I"$base/R236" -I"$base/R213/r35" -I"$base/R213/r213")
cpp=(bridge.cpp "$base/R213/r213/voice.cpp" "$base/R213/r35/envelope.cpp")
sys=/opt/emsdk/upstream
wasm=("$sys/bin/clang" --target=wasm32-unknown-emscripten --sysroot="$sys/emscripten/cache/sysroot" -nostdlib -fno-builtin)
for file in "$base/R207/memory.c" "$base/R236/loader.c"; do
 name=build/$(basename "$file")
 gcc -std=c11 "${flags[@]}" -c "$file" -o "$name.o"
 "${wasm[@]}" -std=c11 "${flags[@]}" -c "$file" -o "$name.wo"
done
g++ -std=c++17 "${flags[@]}" "${cpp[@]}" build/*.c.o -o build/native
"${wasm[@]}" -isystem "$sys/emscripten/cache/sysroot/include/c++/v1" -fno-exceptions -fno-rtti -std=c++17 "${flags[@]}" "${cpp[@]}" build/*.c.wo -Wl,--no-entry,--export=input,--export=output,--export=replay -o build/player.wasm
for stem in cortex-m0plus-context-20001000 cortex-m33-context-20018000; do
 python3 -B "$base/R236/encode.py" "$base/R234/out/$stem.json" build/$stem.bin
 build/native build/$stem.bin > build/$stem.txt
done
node build.mjs
for plan in build/{00,01,10,11}.json;do node verify.mjs "$plan";done
sed 's/"strict": false/"strict": true/' build/01.json >build/invalid.json
if node verify.mjs build/invalid.json 2>build/refusal.txt;then exit 1;fi
grep -q 'Not a canonical replay' build/refusal.txt
rm build/invalid.json
echo 'PASS changed decision refused'
sha256sum build/{player.wasm,index.html}
