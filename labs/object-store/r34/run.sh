#!/bin/bash
# Offline only. Build in a private temporary directory.
set -euo pipefail
cd "$(dirname "$0")"
export PYTHONDONTWRITEBYTECODE=1
T=$(mktemp -d)
echo "Output $T"
X=${PICO_TINYUSB_PATH:-/workspace/labs/probe-hub/labs/probe-hub/build/tinyusb-next}
U=${STUDIO_DIR:-/workspace/labs/usb-descriptors/labs/usb-descriptors/build/studio}
python3 pack.py "$U" "$T/kit"
python3 image.py "$T/kit/1" "$T/kit/2"
for mode in ext embedded discovery bench; do
 cmake -B "$T/$mode" -G Ninja -DPICO_BOARD=pico -DCMAKE_BUILD_TYPE=Release \
   -DPICO_TINYUSB_PATH="$X" \
   -DEMBED="$([ "$mode" = embedded ] && echo "$T/kit/1/bundle.S" || true)" \
   -DDISCOVERY="$([ "$mode" = discovery ] && echo ON || echo OFF)" \
   -DR34_BENCH="$([ "$mode" = bench ] && echo ON || echo OFF)"
 cmake --build "$T/$mode" -j8
done
inc="$T/ext/readonly"
cc -O2 -c "$inc/ff.c" -o "$T/ff.o"
cc -O2 -c "$inc/ffunicode.c" -o "$T/unicode.o"
c++ -std=c++17 -O2 -I"$inc" native.cpp "$T/ff.o" "$T/unicode.o" -o "$T/external"
c++ -std=c++17 -O2 -DEMBED native.cpp "$T/kit/1/bundle.S" -o "$T/builtin"
arm-none-eabi-size "$T"/{embedded,ext}/hub_program.elf
python3 experiment.py "$T"
node check.cjs "$T"/snapshots/{embedded,external,updated}/START.HTM
python3 report.py "$T"
python3 pipeline.py "$T"
bash rehearsal/test.sh "$T"
python3 usb_trace.py
