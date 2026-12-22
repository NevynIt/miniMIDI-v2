#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
flags=(-std=c++17 -Os -Wall -Wextra -Werror -fno-exceptions -fno-rtti -Iruntime)
c++ "${flags[@]}" example.cpp -o "$d/example"
c++ "${flags[@]}" pack.cpp -o "$d/pack"
(cd fixtures
 "$d/pack" "$d/Night.mmp" part.bin part.bin Wood.wav Wood.wav Dusk.wav Dusk.wav LICENSE.txt LICENSE.txt
 cmp Night.mmp "$d/Night.mmp"
 "$d/example" | tee "$d/native")
cmp results/reference.txt "$d/native"
if [[ ${1:-} == all ]]; then
 python3 -c 'from pathlib import Path;print(",".join(map(str,Path("fixtures/Night.mmp").read_bytes())))' > "$d/night.inc"
 /opt/emsdk/upstream/emscripten/em++ "${flags[@]}" -DEMBED -I"$d" example.cpp -sENVIRONMENT=node -sSINGLE_FILE -o "$d/play.js"
 node "$d/play.js" > "$d/wasm"
 cmp "$d/native" "$d/wasm"
 echo "Native file and WASM embedded project match."
 for cpu in cortex-m0plus cortex-m33; do
  arm-none-eabi-g++ "${flags[@]}" -mcpu="$cpu" -mthumb -ffreestanding -fstack-usage -DEMBED -I"$d" -c example.cpp -o "$d/$cpu.o"
  arm-none-eabi-size "$d/$cpu.o"
  sort -k2 -t$'\t' -nr "$d/$cpu.su"|head -4
 done
fi
