#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP && test ! -L /tmp/minimidi-watch-20261219/STOP || exit 1
b=build-r64
mkdir -p "$b/results"
vm=../usb-descriptors/ensemble/dsp-vm
(cd ../usb-descriptors && sha256sum --quiet -c ../dsp-vm/r18/studio.sha256)
cmake -G Ninja -S "$vm" -B "$b/packer" -DCMAKE_BUILD_TYPE=Release \
  -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 > "$b/packer.log"
cmake --build "$b/packer" --target cli --parallel 4 >> "$b/packer.log"
python3 r64/prepare.py
