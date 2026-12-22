#!/bin/bash
# From the committed checkout, after verify.sh with WORK set.
set -euo pipefail
cd "$(dirname "$0")"
: "${WORK:?Set WORK to the verified build directory}"
dest=${1:?Supply a fresh export path}
src=${PARITY:-/mnt/data/miniMIDI-parity}
mkdir "$dest"
dest=$(realpath "$dest")
git -C ../../.. archive HEAD:labs/mmedia/r165 | tar xf - -C "$dest"
git rev-parse HEAD > "$dest/REVISION"
cp "$WORK/arm/crossing.uf2" "$dest/Crossing-RP2040-PiZero.uf2"
cp "$src/R162/WIRING.md" "$dest/"
cp "$src"/R162/{pins,hat}.hpp "$dest/"
mkdir "$dest/evidence"
cp "$src/R162/evidence/pins.txt" "$dest/evidence/"
cp -r "$src/R164/baseline" "$dest/"
mkdir "$dest/reference" "$dest/results"
cp "$src"/R164/reference/{Crossing.mmp,actions.inc,Wood.wav,Dusk.wav,After.mmp,Return.mmp} "$dest/reference/"
cp "$src"/R164/results/{baseline.sha256,events.csv,check.txt,sanitize.txt} "$dest/results/"
tar --sort=name --owner=0 --group=0 --mtime=@1797897600 -C "$src" -czf "$dest/dependencies.tar.gz" R162 R163 R164
cd "$dest"
find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
sha256sum --quiet -c SHA256SUMS
