#!/usr/bin/env bash
# Rebuild the committed Studio and an instrumented version in disposable directories.
set -euo pipefail
cd "$(dirname "$0")/.."
check_stop() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
check_stop
python3 r18/prepare.py
b=build-r18
mkdir -p "$b"/full
git -C ../.. archive 68a258cb8d291e708386e02ea72895a77140dd26 LICENSE labs/usb-descriptors | tar xmf - -C "$b"/full
studio="$b"/full/labs/usb-descriptors
make -C "$studio" studio-pack > "$b"/studio-pack.log 2>&1
check_stop
cp "$studio/build/studio-sim/pico.js" "$b/stock.js"
bash r18/arm.sh baseline > "$b"/arm.log 2>&1
check_stop
python3 r18/integrate.py
cmake --build "$studio/build/studio-sim" --parallel 4 > "$b"/sim.log 2>&1
cp "$studio/build/studio-sim/pico.js" "$b/sim.js"
check_stop
bash r18/web.sh
mkdir -p "$b/results"
node r18/session.cjs
make -C "$studio" test-studio > "$b"/rig.log 2>&1
grep -E 'Unified Studio|Studio passed' "$b"/rig.log
check_stop
bash r18/arm.sh edit > "$b"/edit.log 2>&1
python3 r18/maps.py
bash r18/covers.sh
