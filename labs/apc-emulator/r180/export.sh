#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
dest=${1:-/mnt/data/Crossing-1.5/R180}
test ! -e "$dest"
test -z "$(git status --porcelain -- .)"
mkdir -p "$dest/inputs"
git -C ../../.. archive HEAD:labs/apc-emulator/r180 | tar -xf - -C "$dest"
git rev-parse HEAD > "$dest/REVISION"
cp -R /mnt/data/Crossing-1.5/R178 /mnt/data/miniMIDI-parity/R162 "$dest/inputs/"
cp build/crossing15-*.tar.gz "$dest/"
for arch in armhf arm64; do
    cmp build/$arch.txt evidence/$arch.txt
    mkdir "$dest/evidence/$arch"
    cp build/$arch/build/{After.mmp,events.bin,take.pcm,AAEEA.mmp,Android.mmp} "$dest/evidence/$arch/"
done
cd "$dest"
sha256sum -c evidence/packages.sha256
sha256sum -c pins.sha256
for tree in inputs/R178 inputs/R162; do (cd "$tree";sha256sum --quiet -c SHA256SUMS); done
find . -type f ! -path './SHA256SUMS' -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS
sha256sum --quiet -c SHA256SUMS
sha256sum SHA256SUMS
