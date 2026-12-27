#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export FIRMWARE=${FIRMWARE:-/mnt/data/Firmware}
p=$FIRMWARE
inc=(-Ibuild)
(cd "$p";sha256sum --quiet -c "$OLDPWD/pins")
for n in 204 206 207 208 209 210 211 213 214 215 219 220 223 229 234 236 238 255 269 274;do
 if [ "$n" != 214 ];then (cd "$p/R$n";sha256sum --quiet -c SHA256SUMS);fi
 inc+=(-I"$p/R$n" -I"$p/R$n/include")
done
mkdir -p build
node "$p/R274/verify.mjs" "$p/R274/build/01.json"
python3 -B prepare.py >build/plans.inc
flags=(-O2 -Wall -Wextra -Werror -DHOST236 "${inc[@]}" -I"$p/R213/r35" -I"$p/R213/r213")
src=(slice.c "$p"/R{206/clock,207/memory,209/comm,210/control,211/pixel,214/scheduler,215/async215,219/audio,220/panel,223/binding,229/synth,236/loader,238/storage238,255/manager,269/stream269}.c)
cpp=(pulse.cpp "$p"/R213/{r213/voice,r35/envelope}.cpp)
sys=/opt/emsdk/upstream
wasm=("$sys/bin/clang" --target=wasm32-unknown-emscripten --sysroot="$sys/emscripten/cache/sysroot" -nostdlib -fno-builtin)
san=(-O1 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie)
for file in "${src[@]}";do
 name=build/$(basename "$file")
 gcc -std=c11 "${flags[@]}" "${san[@]}" -c "$file" -o "$name.san.o"
 gcc -std=c11 "${flags[@]}" -c "$file" -o "$name.o"
 "${wasm[@]}" -std=c11 "${flags[@]}" -c "$file" -o "$name.wo"
done
g++ -std=c++17 "${flags[@]}" "${cpp[@]}" build/*.c.o -o build/native
"${wasm[@]}" -isystem "$sys/emscripten/cache/sysroot/include/c++/v1" -fno-exceptions -fno-rtti -std=c++17 "${flags[@]}" "${cpp[@]}" build/*.c.wo -Wl,--no-entry,--export=replay,--export=rows,--export=pcm -o build/slice.wasm
g++ -std=c++17 "${flags[@]}" "${san[@]}" "${cpp[@]}" build/*.c.san.o -o build/sanitized
build/native >build/native.csv
build/sanitized >build/sanitized.csv
cmp build/native.csv build/sanitized.csv
sha256sum -c golden.sha256
node parity.cjs >build/wasm.csv
cmp build/native.csv build/wasm.csv
python3 - <<'PY'
from pathlib import Path
import base64
Path('build/index.html').write_text(Path('page.html').read_text().replace('/*SOUND*/',Path('sound.js').read_text()).replace('WASM_BYTES',base64.b64encode(Path('build/slice.wasm').read_bytes()).decode()))
PY
sha256sum build/{slice.wasm,index.html}
