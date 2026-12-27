set -eu
cd "$(dirname "$0")"
stop(){ test ! -e /workspace/miniMIDI-v2/labs/orchestration/rounds/CONTRACT-DESIGN-STOP; }
stop
F=${FIRMWARE:-/mnt/data/Firmware}
(cd "$F"; sha256sum --quiet -c "$OLDPWD/pins"; for i in 204 207 208 213 229 249 266;do (cd R$i;sha256sum --quiet -c SHA256SUMS);done)
python3 inputs.py
inc=(-Iout -I"$F/R204/include" -I"$F/R207" -I"$F/R208" -I"$F/R229" -I"$F/R249")
flags=(-std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti "${inc[@]}")
for cpu in cortex-m0plus cortex-m33;do
 stop
 for n in 1 3 8;do for w in 1 $n;do
 p=out/$cpu-$n-$w
 arm-none-eabi-g++ "${flags[@]}" -Os -mcpu=$cpu -mthumb -mfloat-abi=soft -ffreestanding -fno-ipa-cp -DSLOTS=$n -DWIDTH=$w -nostdlib -Wl,-T,ram.ld,-e,run bench.cpp voice.cpp -lc -lgcc -o $p.elf
 arm-none-eabi-objcopy -O binary $p.elf $p.bin
 arm-none-eabi-size $p.elf
 if [ "$n" = 1 ];then break;fi
 done;done
done
stop
cp "$F/R213/r213/voice.hpp" out/voice213.hpp
cc -std=c11 -Wall -Wextra -Werror "${inc[@]}" -c "$F/R249/keys.c" -o out/keys.o
c++ "${flags[@]}" -I"$F/R213/r35" -O2 -fsanitize=undefined -fno-sanitize-recover=all replay.cpp voice.cpp out/keys.o "$F/R213/r213/voice.cpp" "$F/R213/r35/envelope.cpp" -o out/replay
out/replay >out/pcm
stop
export PYTHONPATH="${PYTHONPATH:-}:../../../dsp-vm/build-r132/tools"
python3 measure.py >out/counts
cat out/counts
printf '#include "D04R/final/contract.hpp"\n' | c++ "${flags[@]}" -x c++ -fsyntax-only -
if c++ "${flags[@]}" -DOMIT_PB -DEXPORT_SERVICE -fsyntax-only out/original.cpp 2>out/negative; then exit 1; fi
grep -q "no member named .*process" out/negative
printf '#include "D10/final/contract.hpp"\n#include "D12/final/contract.hpp"\n' | c++ "${flags[@]}" -x c++ -fsyntax-only -
for src in out/original out/D03R/final/examples;do
 c++ "${flags[@]}" "$src.cpp" -o out/client
 out/client
done
for src in vm fixture;do
 cc -std=c11 -Wall -Wextra -Werror "${inc[@]}" -c "$F/R266/$src.c" -o out/$src.o
done
c++ "${flags[@]}" -I"$F/R266" -DVM_LIMIT -DOMIT_PB -DEXPORT_SERVICE out/revised.cpp out/vm.o out/fixture.o -o out/revised
out/revised
c++ "${flags[@]}" shapes.cpp voice.cpp -o out/shapes
out/shapes
stop
c++ "${flags[@]}" -O2 -DHOST listen.cpp voice.cpp -o out/listen
out/listen >out/demo
if ! command -v em++ >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null;fi
em++ "${flags[@]}" -O3 listen.cpp voice.cpp --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_history -o out/play.wasm
node verify.cjs
python3 - <<'PY'
from pathlib import Path
import base64,json
rows=[l.split() for l in Path('out/counts').read_text().splitlines()[1:]]
Path('index.html').write_text(Path('page.in').read_text().replace('MODULE',base64.b64encode(Path('out/play.wasm').read_bytes()).decode()).replace('COUNTS',json.dumps(rows)))
PY
cmp out/counts counts.txt
sha256sum -c golden.sha256
