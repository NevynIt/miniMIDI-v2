#!/bin/bash
set -euo pipefail
src=$PWD
arch=armhf
base=/mnt/data/Crossing-1.5/R178
hat=/mnt/data/miniMIDI-parity/R162
source ../r180/env.sh
mkdir -p build/app
cd build/app
tar -xzf /mnt/data/Crossing-1.5/R180/crossing15-armhf.tar.gz --strip-components=1
sha256sum --quiet -c SHA256SUMS
sha256sum --quiet -c banks.sha256
cp "$src/crossing.py" .
"${cc[@]}" "$src/lcd.cpp" -o lcd
"${cc[@]}" -r "$base"/runtime/*.cpp "$base/runtime/vendor/r159/engine.cpp" "$base"/runtime/vendor/r160/src/*.cpp -o ../player.o
"${cc[@]}" -I"$base" "$src/engine.cpp" ../player.o -o crossing
"${cc[@]}" -I"$base" -DHOST "$base/replay.cpp" ../player.o -o ../replay
cd ..
"${qemu[@]}" ./replay app/pack/Crossing.mmp 480
for file in events.bin take.pcm After.mmp; do cmp "$file" "$base/gold/$file"; sha256sum "$file"; done
cd app
python3 -B "$src/preview.py" "${qemu[@]}" ./crossing
