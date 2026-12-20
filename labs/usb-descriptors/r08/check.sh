#!/bin/bash
# Run only against the checkout and the in-memory engines.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
check_stop() { if [[ -e "$stop" || -L "$stop" ]]; then echo STOP; exit 1; fi; }
check_stop
make test-studio
check_stop
cmake -G Ninja -S studio/sim -B build/r08 -DCMAKE_BUILD_TYPE=Release
cmake --build build/r08 -j6
check_stop
python3 -u r08/check.py
