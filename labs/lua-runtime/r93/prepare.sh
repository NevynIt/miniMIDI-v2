#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP
bash r86/prepare.sh
p=build-r93/patch
mkdir -p "$p"
git -C ../.. archive 10cc08607de48bff67017e72e5bd9d96bbb3f3f3:labs/patchbay include src/engine.cpp r06/group.hpp r75/{bridge.hpp,bridge.cpp,inputs.py,replay.json,results/events.csv,results/windows.csv,results/summary.csv} | tar -C "$p" -xf -
python3 -B "$p/r75/inputs.py"
cmp "$p/r75/replay.json" "$p/build-r75/replay.json"
# Keep the R48 header beside its consumer to distinguish it from Lua's instrument.hpp.
cp "$p/build-r75/instrument.hpp" "$p/r75/"
git show e3d003a05a885db07958e427e8df8715c7392902:labs/usb-descriptors/r84/results/summary.json >build-r93/r84.json
python3 -B r93/prepare.py
