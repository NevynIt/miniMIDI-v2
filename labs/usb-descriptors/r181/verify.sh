#!/bin/bash
set -euo pipefail
a=$(realpath "${1:-/mnt/data/Crossing-1.5/R178}")
d=$(realpath -m "${2:-/mnt/data/Crossing-1.5/R181}")
b=build/r181
mkdir -p "$d" "$b"
(cd "$a"; sha256sum --quiet -c SHA256SUMS)
cp -a "$a/." "$b/base/"
cp "${MISSING:-/mnt/data/miniMIDI-parity/R168/projects/Missing.mmp}" "$b/Missing.mmp"
(
 cd "$b/base"
 bash android/host.sh
 bash android/mobile-test.sh
 cmp pack/Pocket.pcm android/assets/Pocket.pcm
 cmp drum-power.csv android/out/drum-power.csv
 node test.cjs
 python3 native.py
 cp Return.mmp android/out/host/
 source android/env.sh
 cd android/out/host
 java -Djava.library.path=. org.minimidi.crossing.Probe check
) | tee "$b/core.txt"
bash r181/run.sh "$a" "$d" | tee "$b/browser.txt"
cp "$b/base/android/out/host/"{AAEEA,Android}.mmp "$d"
cp "$a/pack/Crossing.mmp" "$d"
(cd "$d"; sha256sum Studio.html Classic.html Guide.html *.mmp) |tee "$b/files.txt"
