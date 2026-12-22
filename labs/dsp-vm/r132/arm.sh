#!/usr/bin/env bash
# Build only. No installer, flashing, USB discovery or hardware.
set -euo pipefail
cd "$(dirname "$0")/.."
source r132/flags.sh
stop_check
python3 r132/score.py
d="$out/alpha"
cmake -S r132 -B "$d" -G Ninja -DPICO_BOARD=r9_weact -DCMAKE_BUILD_TYPE=Release \
 -DFETCHCONTENT_FULLY_DISCONNECTED=ON > "$d.config" 2>&1 || { tail -25 "$d.config"; exit 1; }
cmake --build "$d" --parallel "${JOBS:-5}" > "$d.log" 2>&1 ||
  { grep -E 'error:|failed|overflowed|undefined reference' "$d.log" | head -15; exit 1; }
stop_check
arm-none-eabi-size "$d/atlas.elf"
arm-none-eabi-nm -S "$d/atlas.elf" | grep -E 'arenaE$|atlas_(audio|open|scan|prepare)$|[[:space:]]_ZN12_GLOBAL__N_11cE$'
