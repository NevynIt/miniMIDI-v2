set -eu
cd "$(dirname "$0")"
T=${R204:-/mnt/data/Firmware/R204}
(cd "$T"; echo '9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461  SHA256SUMS'|sha256sum -c -; sha256sum --quiet -c SHA256SUMS)
mkdir -p out
flags=(-std=c11 -O3 -Wall -Wextra -Werror -ffp-contract=off)
cc "${flags[@]}" -fPIC -shared kernels.c -o out/host.so
cc "${flags[@]}" -I"$T/include" -fsanitize=undefined -fno-sanitize-recover=all replay.c kernels.c "$T/runner.c" -o out/replay
out/replay > out/replay.txt
for cpu in cortex-m0plus cortex-m33; do
 abi=(-mfloat-abi=soft)
 if [[ $cpu == cortex-m33 ]];then abi=(-mfloat-abi=hard -mfpu=fpv5-sp-d16);fi
 for part in FIXED FLOAT;do
  obj=out/$cpu-$part.o
  arm-none-eabi-gcc "${flags[@]}" -mcpu="$cpu" -mthumb "${abi[@]}" -ffreestanding -fstack-usage -D${part}_ONLY -c kernels.c -o "$obj"
  arm-none-eabi-size -A "$obj"
  arm-none-eabi-nm -u "$obj"
  arm-none-eabi-objdump -dr "$obj" > "$obj.asm"
  if [[ $part == FIXED || $cpu == cortex-m33 ]];then test -z "$(arm-none-eabi-nm -u "$obj")";fi
 done
done
if ! command -v emcc >/dev/null;then source /opt/emsdk/emsdk_env.sh >/dev/null;fi
emcc "${flags[@]}" kernels.c --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_sat208,_add208,_sub208,_mul208,_osc208,_decode208,_encode208,_gain208 -o out/num.wasm
cmp golden.txt out/replay.txt
python3 vectors.py
node verify.cjs
sha256sum out/*.o out/num.wasm wave.inc
python3 - <<'PY'
from pathlib import Path
import base64
Path('numeric208.html').write_text(Path('page.in').read_text().replace('MODULE',base64.b64encode(Path('out/num.wasm').read_bytes()).decode()))
PY
