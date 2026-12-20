#!/usr/bin/env bash
# Run the pinned six-cover gate in the disposable unified tree, with R18 linked.
set -euo pipefail
cd "$(dirname "$0")/.."
b="$PWD/build-r18"
check_stop() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
check_stop
cd "$b/full/labs/usb-descriptors"
cmake -G Ninja -S studio/sim -B build/r08 -DCMAKE_BUILD_TYPE=Release > "$b/covers.log" 2>&1
cmake --build build/r08 -j4 >> "$b/covers.log" 2>&1
check_stop
python3 -u r08/check.py | tee "$b/results/covers.txt"
for ref in be456c0f 4d093f11 2e8ee98d 21f599cf ad229a13 e3675944; do
  grep -q "$ref" "$b/results/covers.txt"
done
