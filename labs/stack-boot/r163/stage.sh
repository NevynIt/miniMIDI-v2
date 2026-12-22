#!/bin/bash
# Export the committed adapter and the exact offline inputs used by the build.
set -euo pipefail
cd "$(dirname "$0")"
dir=${1:-/mnt/data/miniMIDI-parity/R163}
test ! -e "$dir" || { echo "Use a fresh destination" >&2; exit 1; }
test -f build/config3
test -z "$(git status --porcelain -- .)"
mkdir -p "$dir/artifacts"
dir=$(realpath "$dir")
git -C ../../.. archive HEAD:labs/stack-boot/r163 | tar xf - -C "$dir"
git show HEAD:LICENSE > "$dir/LICENSE"
git log -1 --format='labs/stack-boot %H' -- . > "$dir/REVISION"
bash pack.sh "$dir"
cp build/artifacts/*-IO163.uf2 "$dir/artifacts/"
(cd "$dir"
 find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS
 sha256sum --quiet -c SHA256SUMS
 sha256sum SHA256SUMS)
