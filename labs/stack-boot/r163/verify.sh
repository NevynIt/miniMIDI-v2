#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ -f SHA256SUMS ]]; then sha256sum --quiet -c SHA256SUMS; fi
mkdir -p build
bash build.sh | tee build/verified.txt
bash replay.sh | tee build/replayed.txt
diff -u results/replay.txt build/replayed.txt
if [[ -f SHA256SUMS ]]; then
 for f in artifacts/*.uf2; do cmp "$f" "build/$f"; done
 echo 'All four packaged UF2 files match.'
fi
