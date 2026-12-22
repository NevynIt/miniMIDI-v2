#!/bin/bash
# Export committed files with exactly the immutable sources used by verify.sh.
set -euo pipefail
cd "$(dirname "$0")"
dir=${1:-/mnt/data/miniMIDI-parity/R166}
test ! -e "$dir"
test -z "$(git status --porcelain -- .)"
mkdir -p "$dir/artifacts"
dir=$(realpath "$dir")
git -C ../../.. archive HEAD:labs/stack-boot/r166 | tar xf - -C "$dir"
git show HEAD:LICENSE > "$dir/LICENSE"
git log -1 --format='labs/stack-boot %H' -- . > "$dir/REVISION"
cp -r inputs "$dir/"
for pair in r9_weact:WeAct-RP2350B waveshare_rp2040_zero:RP2040-Zero yd163:YD-RP2040;do
 n=${pair#*:}; folder="$dir/artifacts/$n"
 mkdir "$folder"
 cmp "build/release/$n/results.txt" "$dir/results/${pair%:*}.txt"
 cp "build/release/$n/$n-Crossing-v1.uf2" "$folder/"
 (cd "$folder"; sha256sum *.uf2 >SHA256SUMS)
done
(cd "$dir"
 find . -type f ! -path ./SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS
 sha256sum --quiet -c SHA256SUMS
 sha256sum SHA256SUMS)
