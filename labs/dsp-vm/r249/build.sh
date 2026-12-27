set -eu
cd "$(dirname "$0")"
F=${FIRMWARE:-/mnt/data/Firmware}
for n in 204 207 208 229;do
 (cd "$F/R$n"; grep " SHA256SUMS$n$" "$OLDPWD/pins" |sed "s/SHA256SUMS$n/SHA256SUMS/" |sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
done
mkdir -p out
flags=(-std=c11 -O3 -Wall -Wextra -Werror -I"$F/R204/include" -I"$F/R207" -I"$F/R208" -I"$F/R229")
for cpu in cortex-m0plus cortex-m33; do
 for src in rack keys; do
 arm-none-eabi-gcc "${flags[@]}" -Os -mcpu="$cpu" -mthumb -mfloat-abi=soft -ffreestanding -fstack-usage -c $src.c -o out/$cpu-$src.o
 arm-none-eabi-size out/$cpu-$src.o
 arm-none-eabi-nm -u out/$cpu-$src.o
 cat out/$cpu-$src.su
 done
done
src=(rack.c keys.c "$F/R229/synth.c" take.c)
cc "${flags[@]}" -fsanitize=undefined -fno-sanitize-recover=all "${src[@]}" test.c "$F/R207/memory.c" -o out/test
out/test > out/reference.pcm
cc "${flags[@]}" "$F/R229/"{synth,take,fixture,test}.c "$F/R207/memory.c" -o out/solo
out/solo > out/solo.pcm
cmp out/solo.pcm "$F/R229/out/reference.pcm"
if ! command -v emcc >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null;fi
emcc "${flags[@]}" "${src[@]}" --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_history -o out/synth.wasm
node verify.cjs
sha256sum -c golden.sha256
sha256sum out/*.o out/synth.wasm
python3 - <<'PY'
from pathlib import Path
import base64
Path('layers249.html').write_text(Path('page.in').read_text().replace('MODULE',base64.b64encode(Path('out/synth.wasm').read_bytes()).decode()))
PY
