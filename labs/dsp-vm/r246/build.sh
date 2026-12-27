set -eu
cd "$(dirname "$0")"
F=${FIRMWARE:-/mnt/data/Firmware}
for n in 204 207 208 229;do
 (cd "$F/R$n"; grep " SHA256SUMS$n$" "$OLDPWD/pins" |sed "s/SHA256SUMS$n/SHA256SUMS/" |sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
done
mkdir -p out
flags=(-std=c11 -O3 -Wall -Wextra -Werror -I"$F/R204/include" -I"$F/R207" -I"$F/R208" -I"$F/R229")
for cpu in cortex-m0plus cortex-m33; do
 opts=("${flags[@]}" -Os -mcpu="$cpu" -mthumb -mfloat-abi=soft -ffreestanding -ffunction-sections -fdata-sections)
 arm-none-eabi-gcc "${opts[@]}" -fstack-usage -c additive.c -o out/$cpu.o
 arm-none-eabi-size out/$cpu.o
 test -z "$(arm-none-eabi-nm -u out/$cpu.o)"
 cat out/$cpu.su
 arm-none-eabi-gcc "${opts[@]}" -nostdlib -Wl,--gc-sections,-e,setup,-u,pb246,-u,block,-T,ram.ld out/$cpu.o fixture.c "$F/R229/synth.c" -o out/$cpu.elf
 arm-none-eabi-objcopy -O binary out/$cpu.elf out/$cpu.bin
 arm-none-eabi-objdump -d out/$cpu.elf > out/$cpu.asm
done
src=(additive.c "$F/R229/synth.c" take.c)
cc "${flags[@]}" -fsanitize=undefined -fno-sanitize-recover=all "${src[@]}" test.c fixture.c -o out/test
out/test > out/reference.pcm
PYTHONPATH="${PYTHONPATH:-}:/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools" python3 trace.py "$F"
if ! command -v emcc >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null;fi
emcc "${flags[@]}" "${src[@]}" --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_history -o out/synth.wasm
node verify.cjs
sha256sum -c golden.sha256
sha256sum out/*.o out/synth.wasm
python3 - <<'PY'
from pathlib import Path
import base64
Path('partials246.html').write_text(Path('page.in').read_text().replace('ARMCOUNTS',Path('out/counts.json').read_text()).replace('MODULE',base64.b64encode(Path('out/synth.wasm').read_bytes()).decode()))
PY
