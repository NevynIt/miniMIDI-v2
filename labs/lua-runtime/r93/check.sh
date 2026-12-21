#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop"
bash r93/build.sh
build-r93/host/recall source >build-r93/source.lua
build-r93/host/recall >build-r93/trace.csv
test ! -e "$stop"
node -e "require('./build-r93/wasm/recall.js')()" >build-r93/web.csv
cmp build-r93/trace.csv build-r93/web.csv
python3 r93/verify.py
for file in snapshot.lua macro.lua matrix.csv trace.csv; do
  cmp "build-r93/$file" "r93/results/$file"
done
node r93/parity.cjs
test ! -e "$stop"
bash r93/arm/check.sh
diff -u r93/results/arm.json build-r93/arm.json
echo "R93 two Arm runs and 1620 paired-key Studio interleavings passed"
