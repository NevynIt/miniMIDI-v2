set -eu
cd "$(dirname "$0")"
F=${FIRMWARE:-/mnt/data/Firmware}
for n in 204 208 234 252;do
 (cd "$F/R$n"; grep " SHA256SUMS$n$" "$OLDPWD/pins" |sed "s/SHA256SUMS$n/SHA256SUMS/" |sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
done
mkdir -p out
bash assemble.sh
cmp gate.inc out/gate.inc
python3 cases.py "$F"
flags=(-std=c11 -O3 -Wall -Wextra -Werror -I"$F/R204/include" -I"$F/R208" -Iout)
for cpu in cortex-m0plus cortex-m33; do
 arm-none-eabi-gcc "${flags[@]}" -Os -fno-jump-tables -mcpu="$cpu" -mthumb -mfloat-abi=soft -ffreestanding -fstack-usage -c vm.c -o out/$cpu.o
 arm-none-eabi-size -A out/$cpu.o
 test -z "$(arm-none-eabi-nm -u out/$cpu.o)"
 cat out/$cpu.su
done
cc "${flags[@]}" -fsanitize=undefined -fno-sanitize-recover=all vm.c fixture.c demo.c test.c -o out/test
out/test > out/trace.bin
if ! command -v emcc >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null;fi
emcc "${flags[@]}" vm.c fixture.c demo.c --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_audio -o out/synth.wasm
node verify.cjs
sha256sum -c golden.sha256
sha256sum out/*.o out/synth.wasm
python3 - <<'PY'
from pathlib import Path
import base64
Path('window266.html').write_text(Path('page.in').read_text().replace('PATCH_TEXT',Path('gate.dsp').read_text()).replace('MODULE',base64.b64encode(Path('out/synth.wasm').read_bytes()).decode()))
PY
