#!/usr/bin/env bash
# Stage into a new directory from the committed checkout after check.sh.
set -eu
cd "$(dirname "$0")"
out=${1:?new absolute directory}
test "${out:0:1}" = /
test ! -e "$out"
git diff --exit-code HEAD -- .
sha256sum --quiet -c results/baseline.sha256
mkdir -p "$out/bin" "$out/reference"
git -C "$(git rev-parse --show-toplevel)" archive HEAD:labs/virtual-rig/r164 | tar -xf - -C "$out"
git rev-parse HEAD > "$out/REVISION"
cp build/{check,check.wasm,player.wasm,Crossing.html} "$out/bin/"
cp build/{After.mmp,Return.mmp,Crossing.wav} "$out/reference/"
(cd "$out"; find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum >SHA256SUMS; sha256sum --quiet -c SHA256SUMS)
