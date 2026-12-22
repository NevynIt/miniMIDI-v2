#!/bin/bash
# Produce a fresh review folder and archive outside the baseline.
set -euo pipefail
cd "$(dirname "$0")"
base=${1:-/mnt/data/miniMIDI-parity}
out=${2:-$base/R171}
archive=${3:-/mnt/data/Crossing-v1-review.zip}
test ! -e "$archive"
test ! -e "$out"
python3 -B release.py "$base" "$out"
printf 'labs/patchbay %s\n' "$(git rev-parse HEAD)" > "$out/REVISION"
node index.cjs "$out"
(
 cd "$out"
 find . -type f ! -path ./SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS
 sha256sum --quiet -c SHA256SUMS
 sha256sum SHA256SUMS
)
(cd "$(dirname "$out")"; zip -q -r "$archive" "$(basename "$out")")
unzip -tq "$archive"
sha256sum "$archive"
