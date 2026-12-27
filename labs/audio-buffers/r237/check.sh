#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=${FIRMWARE:-/mnt/data/Firmware}
(cd "$d"; sha256sum -c "$OLDPWD/pins"; for i in R204 R206 R207 R219;do (cd "$i";sha256sum --quiet -c SHA256SUMS);done)
b=$(mktemp -d)
trap 'rm -rf "$b"' EXIT
flags=(-I"$d/R219" -I"$d/R204/include" -I"$d/R206" -I"$d/R207" -std=c11 -Wall -Wextra -Werror)
src=(link.c "$d/R219/audio.c" "$d/R206/clock.c" "$d/R207/memory.c" replay.c)
gcc "${flags[@]}" -O2 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all "${src[@]}" -o "$b/test"
"$b/test" > "$b/native"
diff -u golden.csv "$b/native"
echo PASS native
if [[ ${1:-} == pc ]];then exit;fi
/opt/emsdk/upstream/bin/clang --target=wasm32 -mbulk-memory -Oz -fno-builtin -nostdlib "${flags[@]}" "${src[@]}" -Wl,--no-entry,--export=replay,--allow-undefined -o "$b/test.wasm"
node -e 'const m=new WebAssembly.Instance(new WebAssembly.Module(require("fs").readFileSync(process.argv[1])),{env:{emit:(...args)=>console.log(args.join(","))}});process.exit(m.exports.replay())' "$b/test.wasm" > "$b/web"
diff -u golden.csv "$b/web"
echo PASS WASM
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -mcpu=$cpu -mthumb -Os -ffreestanding -fstack-usage -c link.c -o "$b/$cpu.o"
 (cd "$b"; arm-none-eabi-size "$cpu.o"; arm-none-eabi-nm -u "$cpu.o"; cat "$cpu.su"; sha256sum "$cpu.o")
done
