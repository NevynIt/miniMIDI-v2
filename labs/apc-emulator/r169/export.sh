#!/bin/bash
# Export from a clean, committed lab directory into a NEW destination.
set -euo pipefail
cd "$(dirname "$0")"
inputs=${PARITY:-/mnt/data/miniMIDI-parity}
dest=${1:-$inputs/R169}
test ! -e "$dest"
test -z "$(git status --porcelain -- .)"
mkdir -p "$dest/inputs"
git -C ../../.. archive HEAD:labs/apc-emulator/r169 | tar -xf - -C "$dest"
git rev-parse HEAD > "$dest/REVISION"
cp -R "$inputs"/{R162,R164} "$dest/inputs/"
cp build/crossing-*.tar.gz "$dest/"
for arch in armhf arm64; do
    cmp build/$arch.log "evidence/$arch.txt"
    mkdir -p "$dest/evidence/$arch"
    cp build/$arch/build/{events.bin,take.pcm,LinuxAfter.mmp,LinuxReturn.mmp} "$dest/evidence/$arch/"
done
cd "$dest"
sha256sum -c evidence/packages.sha256
(cd inputs; sha256sum -c ../pins.sha256)
for tree in inputs/R162 inputs/R164; do (cd "$tree"; sha256sum --quiet -c SHA256SUMS); done
find . -type f ! -path './SHA256SUMS' -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS
sha256sum --quiet -c SHA256SUMS
sha256sum SHA256SUMS
