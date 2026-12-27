#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
p=${FIRMWARE:-/mnt/data/Firmware}
(cd "$p";sha256sum -c "$OLDPWD/pins";for i in 204 207 209 215 240 258 282;do (cd R$i;sha256sum --quiet -c SHA256SUMS);done)
mkdir -p build
flags=(-I"$p/R258" -I"$p/R209/include" -I"$p/R240" -I"$p/R204/include" -I"$p/R207" -I"$p/R215" -std=c11 -Wall -Wextra -Werror)
src=(room.c "$p/R258/surface.c" "$p/R209/comm.c" "$p/R240/action.c" demo.c "$p/R207/memory.c" "$p/R215/async215.c")
gcc "${flags[@]}" -O1 -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all "${src[@]}" -o build/test
build/test <actions.txt >build/native.csv
diff golden.csv build/native.csv
/opt/emsdk/upstream/bin/clang --target=wasm32 -Oz -nostdlib -fno-builtin "${flags[@]}" "${src[@]}" -Wl,--no-entry -Wl,--export={start,command,field} -o build/action.wasm
cp "$p/R282/build/slice.wasm" build/
node parity.cjs >build/wasm.csv
diff golden.csv build/wasm.csv
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb -Os -ffreestanding -fstack-usage -c room.c -o build/$cpu.o
 arm-none-eabi-size build/$cpu.o
 arm-none-eabi-nm -u build/$cpu.o
 cat build/$cpu.su
done
sha256sum build/{action.wasm,*.o}
python3 - <<'PY'
from pathlib import Path
import base64
Path('build/index.html').write_text(Path('page.html').read_text().replace("/*SOUND*/",Path("sound.js").read_text()).replace("PLAYER_BYTES",base64.b64encode(Path("build/slice.wasm").read_bytes()).decode()).replace('WASM_BYTES',base64.b64encode(Path('build/action.wasm').read_bytes()).decode()))
PY
