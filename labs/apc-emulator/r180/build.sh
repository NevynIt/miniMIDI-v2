#!/bin/bash
set -euo pipefail
src=$(cd "$(dirname "$0")";pwd)
if [[ -d "$src/inputs" ]]; then BASE="$src/inputs/R178"; HAT_SRC="$src/inputs/R162"; fi
base=${BASE:-/mnt/data/Crossing-1.5/R178}
hat=${HAT_SRC:-/mnt/data/miniMIDI-parity/R162}
for dir in "$base" "$hat"; do (cd "$dir"; sha256sum --quiet -c SHA256SUMS); done
mkdir -p "$src/build"
cp -R "$base/android" "$src/build/"
source "$base/android/env.sh"
(cd "$src/build/android"; mkdir -p assets; bash host.sh; bash mobile-test.sh) | tee "$src/build/jni.txt"
javac --release 8 -cp "$src/build/android/out/host" -d "$src/build/android/out/host" "$base/Exchange.java"
for arch in armhf arm64; do (
source "$src/env.sh"
out=$src/build/$arch
mkdir -p "$out/build"
cd "$out/build"
"${cc[@]}" -r "$base"/runtime/*.cpp "$base/runtime/vendor/r159/engine.cpp" "$base"/runtime/vendor/r160/src/*.cpp -o player.o
"${cc[@]}" -I"$base" -DHOST "$base/replay.cpp" player.o -o replay
"${qemu[@]}" ./replay "$base/pack/Crossing.mmp" 480
for f in events.bin take.pcm After.mmp; do cmp "$f" "$base/gold/$f"; sha256sum "$f"; done
"${qemu[@]}" ./replay "$base/Return.mmp"
cp -R "$base/pack" .
source "$src/link.sh"
"$target-readelf" -h crossing |grep Machine
"$target-readelf" -A crossing |grep Tag_CPU_arch: || true
python3 -u -B "$src/test.py" "${qemu[@]}" ./crossing
source "$src/exchange.sh"
python3 -B "$src/capacity.py" "${qemu[@]}" ./crossing
source "$src/package.sh"
) |tee "$src/build/$arch.txt"; done
cd "$src/build"
cmp armhf/build/AAEEA.mmp arm64/build/AAEEA.mmp
cmp armhf/build/Android.mmp arm64/build/Android.mmp
sha256sum crossing15-*.tar.gz | tee packages.sha256
