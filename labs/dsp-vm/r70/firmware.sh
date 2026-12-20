#!/usr/bin/env bash
# The planner runs inside Studio's command handler. No flash, serial or GPIO access.
set -euo pipefail
cd "$(dirname "$0")/.."
b="$PWD/build-r70"
source tools/studio-trial.sh
if [[ ${1:-} != --variant ]]; then
    build_stock_studio
    if [[ ${1:-} == --stock ]]; then exit; fi
fi
require_running
python3 r70/overlay.py
build_studio_image capacity
require_running
make -C "$u" test-studio > "$b/integrated.log" 2>&1
grep -E 'R70|Studio passed' "$b/integrated.log"
python3 r70/maps.py
