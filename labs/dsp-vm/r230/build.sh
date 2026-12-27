set -eu
cd "$(dirname "$0")"
F=${FIRMWARE:-/mnt/data/Firmware}
for n in 204 207 208;do
 (cd "$F/R$n"; grep " SHA256SUMS$n$" "$OLDPWD/pins" |sed "s/SHA256SUMS$n/SHA256SUMS/" |sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
done
mkdir -p out
flags=(-std=c11 -O3 -Wall -Wextra -Werror -I"$F/R204/include" -I"$F/R207" -I"$F/R208")
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -Os -mcpu="$cpu" -mthumb -mfloat-abi=soft -ffreestanding -fstack-usage -c pcm.c -o out/$cpu.o
 arm-none-eabi-size -A out/$cpu.o
 test -z "$(arm-none-eabi-nm -u out/$cpu.o)"
 cat out/$cpu.su
 arm-none-eabi-gcc "${flags[@]}" -Os -mcpu="$cpu" -mthumb -mfloat-abi=soft -ffreestanding -fstack-usage -c ratio.c -o out/$cpu-rate.o
 arm-none-eabi-size out/$cpu-rate.o; arm-none-eabi-nm -u out/$cpu-rate.o; cat out/$cpu-rate.su
done
cc "${flags[@]}" -fsanitize=undefined -fno-sanitize-recover=all pcm.c ratio.c take.c test.c "$F/R207/memory.c" -o out/test
out/test > out/reference.pcm
if ! command -v emcc >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null;fi
emcc "${flags[@]}" pcm.c ratio.c take.c --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_history -o out/synth.wasm
node verify.cjs
sha256sum -c golden.sha256
sha256sum out/*.o out/synth.wasm
python3 - <<'PY'
from pathlib import Path
import base64
Path('cursor230.html').write_text(Path('page.in').read_text().replace('MODULE',base64.b64encode(Path('out/synth.wasm').read_bytes()).decode()))
PY
