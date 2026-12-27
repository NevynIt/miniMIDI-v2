set -eu
cd "$(dirname "$0")"
F=${FIRMWARE:-/mnt/data/Firmware}
for n in 204 207 209 210;do
 (cd "$F/R$n"; grep " SHA256SUMS$n$" "$OLDPWD/pins" |sed "s/SHA256SUMS$n/SHA256SUMS/" |sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
done
mkdir -p out
flags=(-std=c11 -O3 -Wall -Wextra -Werror -I"$F/R204/include" -I"$F/R207" -I"$F/R209/include" -I"$F/R210/include")
for cpu in cortex-m0plus cortex-m33; do
 opts=("${flags[@]}" -Os -mcpu="$cpu" -mthumb -mfloat-abi=soft -fno-jump-tables -ffreestanding -ffunction-sections -fdata-sections)
 arm-none-eabi-gcc "${opts[@]}" -fstack-usage -c cv.c -o out/$cpu.o
 arm-none-eabi-size out/$cpu.o
 arm-none-eabi-nm -u out/$cpu.o
 cat out/$cpu.su
 arm-none-eabi-gcc "${opts[@]}" -nostdlib -Wl,--gc-sections,-e,replay,-T,ram.ld,-Map,out/$cpu.map out/$cpu.o fixture.c  -o out/$cpu.elf
 arm-none-eabi-objcopy -O binary out/$cpu.elf out/$cpu.bin
 arm-none-eabi-size out/$cpu.elf
done
src=(cv.c  "$F/R210/control.c" take.c fixture.c)
cc "${flags[@]}" -fsanitize=undefined -fno-sanitize-recover=all "${src[@]}" test.c "$F/R209/comm.c" -lm -o out/test
out/test > out/reference.pcm 2>out/check.txt || { cat out/check.txt; exit 1; }
cat out/check.txt
PYTHONPATH="${PYTHONPATH:-}:/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools" python3 trace.py
if ! command -v emcc >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null;fi
emcc "${flags[@]}" "${src[@]}" -lm --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_history -o out/synth.wasm
node verify.cjs
sha256sum -c golden.sha256
arm-none-eabi-gcc -dumpfullversion
sha256sum out/*.bin out/*.o out/synth.wasm
python3 - <<'PY'
from pathlib import Path
import base64
Path('cv233.html').write_text(Path('page.in').read_text().replace('MODULE',base64.b64encode(Path('out/synth.wasm').read_bytes()).decode()))
PY
