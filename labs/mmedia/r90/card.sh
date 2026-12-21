#!/usr/bin/env bash
# Build the simulated card from the R65 blank volume and FatFs configuration.
set -euo pipefail
cd "$(dirname "$0")/.."
work=${1:?provide scratch directory}
test ! -e /tmp/minimidi-watch-20261219/STOP
test ! -L /tmp/minimidi-watch-20261219/STOP
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
git -C ../.. show 45009875cc35:labs/object-store/r65/prepare.py > "$work/prepare.py"
if [[ ! -d "$work/NIGHT 8" ]]; then node r46/pack.mjs build "$work/NIGHT 8"; fi
node r46/pack.mjs verify "$work/NIGHT 8"
python3 "$work/prepare.py" "$work" "${PICO_SDK_PATH:-/opt/pico-sdk}/lib/tinyusb/lib/fatfs/source"
for source in ff ffunicode; do
  emcc -Oz -c "$work/$source.c" -o "$work/$source.o"
done
em++ -Oz -std=c++17 -I"$work" r90/card.cpp "$work"/{ff,ffunicode}.o --no-entry \
  -sSTANDALONE_WASM -sFILESYSTEM=0 -sEXPORTED_FUNCTIONS=_image,_data,_name,_count,_remount,_folder,_move,_removeFile,_transfer \
  -o "$work/card.wasm"
python3 - "$work" <<'PY'
import sys
from pathlib import Path
from base64 import b64encode
root = Path(sys.argv[1])
img = (root/'blank.img').read_bytes()
assert len(img) == 8*1024*1024 and int.from_bytes(img[11:13], 'little') == 512 and img[13] == 2
assert not any(img[516:33*512]+img[33*512+4:]) and img[33*512:33*512+4]==img[512:516]
with (root/'fatfs.js').open('w') as f:
    print('// R65 memory-only card and FatFs. Rebuild with r90/card.sh. See public/credits.txt.', file=f)
    for name, raw in [('boot',img[:516]),('fs',(root/'card.wasm').read_bytes())]:
        print("export const",name,"= '"+b64encode(raw).decode()+"';",file=f)
        print(name,len(raw),'bytes')
PY
