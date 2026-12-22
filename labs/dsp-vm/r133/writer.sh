#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
source r132/flags.sh
stop_check
(cd build-r132; sha256sum -c ../r132/results/pack.sha256; cd folder; sha256sum --quiet -c ../files.sha256)
b="$PWD/build-r133"
mkdir -p "$b"
git -C ../.. archive f11c27b5858d labs/object-store/{r103,usb-bank/pack.py} | tar xf - -C "$b"
python3 -B r133/writer.py
cd "$b/labs/object-store/r103/hub"
bash build.sh "$b/store" stage
bash rehearse.sh "$b/store" > "$b/rehearsal"
grep 'STAGE result' "$b/rehearsal"
