set -eu
cd "$(dirname "$0")"
F=${FIRMWARE:-/mnt/data/Firmware}
for n in 204 207 209;do
 (cd "$F/R$n"; grep " SHA256SUMS$n$" "$OLDPWD/pins" |sed "s/SHA256SUMS$n/SHA256SUMS/" |sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
done
mkdir -p out
flags=(-std=c11 -O3 -Wall -Wextra -Werror -I"$F/R204/include" -I"$F/R207" -I"$F/R209/include")
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -Os -mcpu="$cpu" -mthumb -mfloat-abi=soft -ffreestanding -fstack-usage -c transform.c -o out/$cpu.o
 arm-none-eabi-size -A out/$cpu.o
 test -z "$(arm-none-eabi-nm -u out/$cpu.o)"
 cat out/$cpu.su
done
cc "${flags[@]}" -fsanitize=undefined -fno-sanitize-recover=all transform.c demo.c test.c "$F/R209/comm.c" "$F/R207/memory.c" -o out/test
out/test > out/trace.txt
if ! command -v emcc >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null;fi
emcc "${flags[@]}" transform.c demo.c --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render -o out/synth.wasm
node verify.cjs
cmp golden.txt out/trace.txt
sha256sum out/*.o out/synth.wasm
python3 - <<'PY'
from pathlib import Path
import base64
Path('chord225.html').write_text(Path('page.in').read_text().replace('MODULE',base64.b64encode(Path('out/synth.wasm').read_bytes()).decode()))
PY
