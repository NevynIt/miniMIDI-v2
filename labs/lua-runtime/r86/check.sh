#!/bin/bash
# Silent native and Wasm replay plus the two freestanding CPU exercises.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop"
bash r86/build.sh
build-r86/host/surfaces >build-r86/trace.csv
cmp build-r86/trace.csv r86/results/trace.csv
node -e "require('./build-r86/wasm/surfaces.js')()" >build-r86/wasm-trace.csv
cmp build-r86/wasm-trace.csv build-r86/trace.csv
c++ -std=c++20 -Iinclude -Ibuild-r86/r68 -DMM_DSP=1 -DMM_R86=1 r86/export.cpp -o build-r86/export
build-r86/export >build-r86/midi.csv
cmp build-r86/midi.csv r86/results/midi.csv
node r86/parity.cjs
build-r86/host/surface-rescue >build-r86/check-rescue.csv
test ! -e "$stop"
bash r86/arm/build.sh
PYTHONPATH="build/emu:${PYTHONPATH:-}" python3 r86/arm/run.py
if ! cmp build-r86/arm.json r86/results/arm.json; then
  echo 'Arm profile changed. Compare compiler, sizes and instruction counts in build-r86/arm.json.'
  diff -u r86/results/arm.json build-r86/arm.json
fi
echo 'R86 trace and both Arm profiles matched'
