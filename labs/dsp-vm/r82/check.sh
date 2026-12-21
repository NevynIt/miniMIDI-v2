#!/usr/bin/env bash
# No hardware access. Recreate host checks from the same Studio sources.
set -euo pipefail
cd "$(dirname "$0")/.."
running() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
running
bash r82/build.sh
source r64/flags.sh
g++ "${flags[@]}" -Werror -O3 -Ibuild-r82/pico r82/host.cpp "${sources[@]}" -o build-r82/host
build-r82/host >build-r82/reference.bin
running
python3 -B r82/evidence.py
if [[ ${1:-} == --studio ]]; then
    bash r82/firmware.sh
    for f in studio.txt links.csv; do cmp build-r82/results/$f r82/results/$f; done
fi
