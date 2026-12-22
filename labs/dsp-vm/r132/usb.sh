#!/usr/bin/env bash
# Build R103's exact read-only FatFs and compare a read-only seek-enabled
# variant. Use an ordinary disposable FAT16 file, no USB device or host.
set -euo pipefail
cd "$(dirname "$0")/.."
source r132/flags.sh
stop_check
git -C ../.. show f11c27b5858d74747d3e729b66fa663537c878fe:labs/object-store/usb-bank/pack.py >"$out/config103.py"
python3 - "$out" "$PICO_SDK_PATH" <<'PY'
from pathlib import Path
import re,sys
out=Path(sys.argv[1])
# Reuse only the FatFs config section from the pinned pack builder.
p=(out/'config103.py').read_text()
b=out/'usb3'
b.mkdir(exist_ok=True)
exec(p[p.index("fat=Path(sys.argv[2])"):])
PY
mkdir -p "$out/usb2"
cp "$out"/usb3/{ff.h,ff.c,ffunicode.c,diskio.h} "$out/usb2/"
sed 's/^#define FF_FS_MINIMIZE 3$/#define FF_FS_MINIMIZE 2/' "$out/usb3/ffconf.h" >"$out/usb2/ffconf.h"
python3 r132/score.py
python3 r132/scatter.py
g++ "${cpp[@]}" -c -Ir35 -Ir132 -I"$out" r132/fixed.cpp -o "$out/ub-fixed.o"
for minimize in 3 2; do
    stop_check
    d="$out/usb$minimize"
    for src in "$d"/{ff,ffunicode}.c; do
        gcc -O2 -ffunction-sections -fdata-sections -c "$src" -o "$d/$(basename "$src" .c).o"
    done
    arm-none-eabi-g++ "${arm[@]}" "${cpp[@]}" -I"$d" "${inc[@]}" -c r132/usb.cpp -o "$d/step103.o"
    g++ "${cpp[@]}" -I"$d" "${inc[@]}" r132/usb.cpp "$out"/{ub-fixed,platform_util,sha256}.o \
        "$d"/{ff,ffunicode}.o -Wl,--gc-sections -o "$d/check"
    (cd "$out" && echo "Original index" && "$d/check" && echo "Scattered index" && "$d/check" scattered)
done
