#!/usr/bin/env bash
# Link check only, no deployment. Isolate both arms of the comparison from
# the normal build and keep the USB disk identical. No card reader or I/O test.
set -euo pipefail
cd "$(dirname "$0")/.."
bash r99/prepare.sh
out=$PWD/build-r99
mkdir -p "$out/link"
cp -r "$out"/labs "$out"/link/
cd "$out/link/labs/apc-emulator"
cp performance/music.hpp "$out/link/layer.hpp"
git -C "$out/.." show 7abeff13487f99edf4a90ba75ce760a6afa2f92e:labs/apc-emulator/performance/music.hpp > performance/music.hpp
sed 's/for board in weact_r80 pico2 pico/for board in weact_r80/' performance/pico.sh > performance/link.sh
bash performance/build.sh web
printf 'mode,text,data,bss,flash,staticRAM\n' > "$out/arm.csv"
for mode in baseline attacks; do
  [[ ! -e /tmp/minimidi-watch-20261219/STOP && ! -L /tmp/minimidi-watch-20261219/STOP ]]
  if [[ $mode == attacks ]]; then
    cp "$out/link/layer.hpp" performance/music.hpp
    # Reserve the complete preload buffer. Externally visible to the linker,
    # zero at startup. The SD bank stays empty in this offline size comparison.
    python3 - <<'PY'
from pathlib import Path
src=Path('performance/pico.cpp')
s=src.read_text().replace('#include "panel.hpp"', '#include "panel.hpp"\n#include "embedded.hpp"')
s=s.replace('  panel.init();','''  panel.init();
  static mmb1::Bank flash, card;
  static uint8_t arena[mmb1::sd_limit];
  asm volatile("" : : "r"(arena) : "memory");
  mmb1::decode(mmb1::embedded,sizeof mmb1::embedded,flash);
  panel.m.attacks.bind(&card,&flash);''')
src.write_text(s)
PY
  fi
  bash performance/link.sh
  elf=build/live/weact_r80/apc_live.elf
  arm-none-eabi-size "$elf" | awk -v mode="$mode" 'NR==2{print mode","$1","$2","$3","$1+$2","$2+$3}' >> "$out/arm.csv"
  arm-none-eabi-nm -S --size-sort --demangle "$elf" > "$out/$mode.map.txt"
done
grep -E 'arena|mmb1::embedded' "$out/attacks.map.txt"
cat "$out/arm.csv"
