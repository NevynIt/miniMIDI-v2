set -eu
cd "$(dirname "$0")"
F=${FIRMWARE:-/mnt/data/Firmware}
for n in 204 207 234 252;do
 (cd "$F/R$n"; grep " SHA256SUMS$n$" "$OLDPWD/pins" |sed "s/SHA256SUMS$n/SHA256SUMS/" |sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
done
mkdir -p out
flags=(-std=c11 -O3 -Wall -Wextra -Werror -I"$F/R204/include" -I"$F/R207")
for cpu in cortex-m0plus cortex-m33; do
 opts=("${flags[@]}" -Os -mcpu="$cpu" -mthumb -mfloat-abi=soft -ffreestanding -fstack-usage)
 for src in mixed scale;do
 arm-none-eabi-gcc "${opts[@]}" -c $src.c -o out/$cpu-$src.o
 cat out/$cpu-$src.su
 done
 for base in 20001000 20018000;do
 p=out/$cpu-$base
 arm-none-eabi-gcc "${opts[@]}" -nostdlib -Wl,-e,mix_pb267,-Ttext=0x$base out/$cpu-{mixed,scale}.o -o $p.elf
 arm-none-eabi-objcopy -O binary $p.elf $p.bin
 arm-none-eabi-size $p.elf
 done
done
cc "${flags[@]}" -fsanitize=undefined -fno-sanitize-recover=all mixed.c scale.c take.c test.c -o out/test
out/test >out/reference.pcm
grep "00.bin$" golden.sha256 | sha256sum -c -
R234="$F/R234" PYTHONPATH="$F/R234:$F/R252:${PYTHONPATH:-}:/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools" python3 -B check.py
if ! command -v emcc >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null;fi
emcc "${flags[@]}" mixed.c scale.c take.c --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_history -o out/synth.wasm
node verify.cjs
sha256sum -c golden.sha256
arm-none-eabi-gcc -dumpfullversion
sha256sum out/*.bin out/*.o out/synth.wasm
python3 - <<'PY'
from pathlib import Path
import base64
Path('mix267.html').write_text(Path('page.in').read_text().replace('MODULE',base64.b64encode(Path('out/synth.wasm').read_bytes()).decode()))
PY
