#!/usr/bin/env bash
# Build the spare. Regression build the three-port bench only under build/r74.
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP || exit 125
mkdir -p build/r74
bash tools/build.sh four
python3 -B tests/check_usb.py artifacts/zero/probe-hub-zero-four.elf
python3 -B r74/image.py
python3 -B tools/resources.py
test ! -e /tmp/minimidi-watch-20261219/STOP || exit 125
dir=build/r74/bench
cmake -G Ninja -B "$dir" -S . -DPICO_BOARD=waveshare_rp2040_zero -DPROFILE=bench \
    -DHUB_REV="$(git rev-parse --short=12 HEAD)" -DCMAKE_BUILD_TYPE=Release
cmake --build "$dir" -j4
cp "$dir"/hub_program.elf build/r74/regression-bench.elf
python3 -B tests/check_usb.py build/r74/regression-bench.elf
