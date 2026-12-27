#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
out=${OUT:-/mnt/data/R186}
mkdir -p "$out"
test ! -e "$out/miniMIDI-Zero-IT-1.5.img.xz"
bash player.sh
python3 image.py
xz -T12 -1 -c build/Zero.img > "$out/miniMIDI-Zero-IT-1.5.img.xz"
(cd "$out"; sha256sum miniMIDI-Zero-IT-1.5.img.xz > miniMIDI-Zero-IT-1.5.img.xz.sha256)
