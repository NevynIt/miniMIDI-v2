#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
base=${BASE:-/mnt/data/Firmware}
for n in 204 206 207; do
 (cd "$base/R$n"; sha256sum --quiet -c SHA256SUMS)
done
(cd "$base"; sha256sum R{204,206,207}/SHA256SUMS) | diff - pins
mkdir -p build
awk -F, 'NR>1{printf "{%s,{%s,%s,%s}},\n",$1,$3,$4,$5}' crossing.csv >build/events.inc
a="$base/R204"; b="$base/R206"; c="$base/R207"
flags=(-std=c11 -O2 -Wall -Wextra -Werror -Ibuild -I"$a/include" -I"$a/examples" -I"$b" -I"$c")
src=(scheduler.c demo.c "$a"/examples/{pb,rr,call}.c "$b/clock.c" "$c/memory.c")
gcc "${flags[@]}" "${src[@]}" -o build/demo
build/demo >build/native.csv
diff golden.csv build/native.csv
/opt/emsdk/upstream/bin/clang --target=wasm32 -nostdlib -fno-builtin "${flags[@]}" "${src[@]}" -Wl,--no-entry,--export=replay,--export=rows -o build/demo.wasm
node parity.cjs >build/wasm.csv
diff golden.csv build/wasm.csv
gcc "${flags[@]}" -pthread scheduler.c test.c -o build/test
build/test
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -mfloat-abi=soft -ffreestanding -fstack-usage -c scheduler.c -o build/$cpu.o
 arm-none-eabi-size build/$cpu.o
 arm-none-eabi-nm -u build/$cpu.o
 cat build/$cpu.su
done
sha256sum build/{demo,demo.wasm,*.o}
echo PASS
python3 - <<'PY'
from pathlib import Path
import base64
Path('build/index.html').write_text(Path('page.html').read_text().replace('WASM_BYTES',base64.b64encode(Path('build/demo.wasm').read_bytes()).decode()))
PY
