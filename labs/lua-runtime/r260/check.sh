#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
p=${FIRMWARE:-/mnt/data/Firmware}
(cd "$p";sha256sum -c "$OLDPWD/pins";for i in 204 207 210 215 224 240;do (cd R$i;sha256sum --quiet -c SHA256SUMS);done)
mkdir -p build
flags=(-I"$p/R204/include" -I"$p/R207" -I"$p/R210/include" -I"$p/R215" -I"$p/R224" -I"$p/R240" -std=c11 -Wall -Wextra -Werror)
src=(mapping.c demo.c "$p/R207/memory.c" "$p/R215/async215.c" "$p/R210/control.c" "$p/R224/values.c" "$p/R240/action.c")
gcc "${flags[@]}" -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all "${src[@]}" -o build/test
build/test <inputs >build/native.csv
/opt/emsdk/upstream/bin/clang --target=wasm32 -Oz -nostdlib -fno-builtin "${flags[@]}" "${src[@]}" -Wl,--no-entry -Wl,--export={reset,run,field} -o build/map.wasm
node parity.cjs >build/wasm.csv
diff golden.csv build/native.csv
diff golden.csv build/wasm.csv
echo 'PASS native and WASM golden trace'
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -ffreestanding -fstack-usage -c mapping.c -o build/$cpu.o
 arm-none-eabi-size build/$cpu.o
 arm-none-eabi-nm -u build/$cpu.o
 cat build/$cpu.su
done
sha256sum build/{map.wasm,*.o}
python3 - <<'PY'
from pathlib import Path
import base64
Path('build/r260.html').write_text(Path('page.html').read_text().replace('WASM_BYTES',base64.b64encode(Path('build/map.wasm').read_bytes()).decode()).replace('TRACE_INPUT',Path('inputs').read_text().strip()))
PY
