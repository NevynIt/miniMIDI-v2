set -euo pipefail
cd "$(dirname "$0")"
export BASE=${BASE:-/mnt/data/Firmware}
(cd "$BASE";sha256sum --quiet -c -) <pins
for i in 204 205 207 213 217 234 236;do (cd "$BASE/R$i";sha256sum --quiet -c SHA256SUMS);done
mkdir -p build
flags=(-I"$BASE/R204/include" -I"$BASE"/R{205,207,217,236} -I"$BASE/R209/include" -std=c11 -Os -Wall -Wextra -Werror)
gcc "${flags[@]}" -shared -fPIC identity.c "$BASE"/{R205/boot205,R217/registry}.c -o build/owner.so
arm-none-eabi-gcc "${flags[@]}" -mcpu=cortex-m33 -ffreestanding -mthumb -nostdlib -ffunction-sections -fdata-sections -Wl,-Ttext=0x20030000,--gc-sections,-e,prepare236,-u,advance236,-u,run236,-u,mm_init "$BASE"/{R236/loader,R207/memory}.c -lgcc -o build/stage.elf
arm-none-eabi-size build/stage.elf
arm-none-eabi-objcopy -O binary build/stage.elf build/stage.bin
sha256sum build/stage.bin
export PYTHONPATH="$BASE/R236:/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools:${PYTHONPATH:-}"
for i in 1 2 3; do
 for fault in cold halt reset copy verify stage init start; do
   python3 -B replay.py "$i" "$fault" > "build/$i-$fault.json"
 done
done
python3 - <<'PY'
import json,pathlib
p=pathlib.Path('build')
out={f'{i}-{f}':json.loads((p/f'{i}-{f}.json').read_text()) for i in (1,2,3) for f in ('cold','halt','reset','copy','verify','stage','init','start')}
(p/'trace.json').write_text(json.dumps(out,separators=(',',':'))+'\n')
print(len(out),'scenarios',sum(len(r) for r in out.values()),'trace rows')
PY
cmp trace.json build/trace.json
