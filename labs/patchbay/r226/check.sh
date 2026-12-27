#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=${FIRMWARE:-/mnt/data/Firmware}
verify(){
 (cd "$d/$1"; echo "$2  SHA256SUMS" | sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
}
verify R204 9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461
verify R207 bb1389e53d94103b15f03c988a85a5b0852ccb631b7923bc925b49ad5bd612d6
verify R208 db1d0c7dc34f5960428c7f43d70554a12484b20735f5b20b4eb85138959d76c2
b=$(mktemp -d)
trap 'rm -rf "$b"' EXIT
flags=(-I"$d/R204/include" -I"$d/R207" -I"$d/R208" -std=c11 -Wall -Wextra -Werror)
for f in test demo;do
 gcc "${flags[@]}" -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all mix.c "$d/R207/memory.c" "$f.c" -o "$b/$f"
done
"$b/test"
"$b/demo" > "$b/native"
/opt/emsdk/upstream/bin/clang --target=wasm32 -Oz -nostdlib -fno-builtin "${flags[@]}" mix.c demo.c -Wl,--no-entry,--export=render,--export=samples,--export=restart,--export=meter -o "$b/demo.wasm"
node parity.cjs "$b/demo.wasm" 3>"$b/wasm" | tee "$b/hashes"
cmp "$b/native" "$b/wasm"
if [[ ${1:-} == refresh ]];then cp "$b/hashes" golden.txt;fi
diff golden.txt "$b/hashes"
echo 'PASS native/wasm 24000 blocks PCM and meters'
arm-none-eabi-gcc --version|head -1
for cpu in cortex-m0plus cortex-m33; do
 echo "$cpu"
 arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -ffreestanding -fstack-usage -ffunction-sections -c mix.c -o "$b/mix.o"
 echo '#include "mix.h"
 char state[sizeof(p03_mix)];' | arm-none-eabi-gcc -I. "${flags[@]}" -mcpu="$cpu" -mthumb -x c -c -o "$b/size.o" -
 (cd "$b"; arm-none-eabi-size mix.o; arm-none-eabi-nm -S -t d size.o; cat mix.su; sha256sum mix.o; arm-none-eabi-nm -u mix.o; arm-none-eabi-objdump -r mix.o)
 (cd "$b"; arm-none-eabi-ld --gc-sections -e p03_pb -Ttext=0x20000000 mix.o -o pb.elf; arm-none-eabi-size pb.elf; arm-none-eabi-nm pb.elf | grep " T "; sha256sum pb.elf)
done
if [[ ${1:-} == refresh ]];then cp "$b/demo.wasm" demo.wasm;fi
cmp demo.wasm "$b/demo.wasm"
python3 - "$b/index.html" <<'PY'
from pathlib import Path
import base64,html,sys
read=lambda p:Path(p).read_text()
Path(sys.argv[1]).write_text(read("page.in").replace("@@SOUND@@",read("sound.js")).replace("@@WASM@@",base64.b64encode(Path("demo.wasm").read_bytes()).decode()).replace("@@NOTICE@@",html.escape(read("LICENSE")+read("DSP-NOTICE.md"))))
PY
if [[ ${1:-} == refresh ]];then cp "$b/index.html" index.html;fi
cmp index.html "$b/index.html"
