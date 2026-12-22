#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r132/compile.sh
source r132/flags.sh
stop_check
python3 r132/pack.py
for src in "$fat"/{ff,ffunicode}.c "$tls"/library/{sha256,platform_util}.c; do
    gcc -I"$tls/include" -I"$fat" -ffunction-sections -fdata-sections -O2 -c "$src" -o "$out/$(basename "$src" .c).o"
done
g++ "${cpp[@]}" "${inc[@]}" -DR132_SEED r132/{seed,snapshot}.cpp "$os/r91/media.cpp" \
    "$out"/{ff,ffunicode,platform_util,sha256}.o -Wl,--gc-sections -o "$out/seed"
cd "$out"
./seed
./seed folder
(cd folder && find . -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum >../files.sha256)
sha256sum ATLAS.FAT folder/ATLAS.IDX
cd ..
g++ "${cpp[@]}" "${inc[@]}" r132/{volume,snapshot,flash}.cpp \
  "$out"/{ff,ffunicode,platform_util,sha256}.o -Wl,--gc-sections -o "$out/volume"
(cd "$out" && ./volume)
(cd "$out" && sha256sum -c ../r132/results/pack.sha256 && cmp objects.csv ../r132/results/objects.csv)
