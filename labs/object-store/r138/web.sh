#!/usr/bin/env bash
# Build the same save, mount, read and R134 loader with synthetic sectors.
set -euo pipefail
cd "$(dirname "$0")"
b=$(realpath -m "$1")/r138
bash prepare.sh "$b"
python3 -B report.py "$b"
cmp results/summary.csv "$b/summary.csv"
for src in ff ffunicode; do emcc -Oz -c "$b/$src.c" -o "$b/$src.o"; done
em++ -Oz -std=c++17 -DR14 -DR134_SMALL -DR12_PAGES=8 -I"$b" -I"$b/labs/dsp-vm" -I"$b/labs/mmedia/r134" \
  browser.cpp disk.cpp "$b"/{ff,ffunicode}.o --no-entry -fno-exceptions -fno-rtti \
  -sSTANDALONE_WASM -sFILESYSTEM=0 -sEXPORTED_FUNCTIONS=_demo138,_audio138,_fixture138 -o "$b/media.wasm"
node parity.cjs "$b/media.wasm"
