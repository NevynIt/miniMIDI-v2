#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
p=${FIRMWARE:-/mnt/data/Firmware}
(cd "$p";sha256sum -c "$OLDPWD/pins";for i in 204 207 215;do (cd R$i;sha256sum --quiet -c SHA256SUMS);done)
mkdir -p build
flags=(-I"$p/R204/include" -I"$p/R207" -I"$p/R215" -std=c11 -Wall -Wextra -Werror)
src=(action.c demo.c "$p/R207/memory.c" "$p/R215/async215.c")
gcc "${flags[@]}" -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all "${src[@]}" "$p/R204/runner.c" test.c -o build/test
build/test >build/native.csv
diff golden.csv build/native.csv
/opt/emsdk/upstream/bin/clang --target=wasm32 -Oz -nostdlib -fno-builtin "${flags[@]}" "${src[@]}" -Wl,--no-entry -Wl,--export={start,send_action,repeat_action,reconnect,step,read_value} -o build/action.wasm
node parity.cjs >build/wasm.csv
diff golden.csv build/wasm.csv
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -ffreestanding -fstack-usage -c action.c -o build/$cpu.o
 arm-none-eabi-size build/$cpu.o
 arm-none-eabi-nm -u build/$cpu.o
 cat build/$cpu.su
done
sha256sum build/{action.wasm,*.o}
python3 - <<'PY'
from pathlib import Path
import base64
Path('build/index.html').write_text(Path('page.html').read_text().replace('WASM_BYTES',base64.b64encode(Path('build/action.wasm').read_bytes()).decode()))
PY
