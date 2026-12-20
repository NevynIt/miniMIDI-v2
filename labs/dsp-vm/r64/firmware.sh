#!/usr/bin/env bash
# Build the complete pinned Studio in an ignored directory. No flashing or device access.
set -euo pipefail
cd "$(dirname "$0")/.."
b="$PWD/build-r64"
source tools/studio-trial.sh
if [[ ${1:-} != --variants ]]; then
    build_stock_studio
    if [[ ${1:-} == --stock ]]; then exit; fi
fi
require_running
bash r64/prepare.sh
for mode in duo next compact shared; do
    require_running
    python3 r64/overlay.py "$mode"
    build_studio_image "$mode"
    make -C "$u" test-studio > "$b/$mode-test.log" 2>&1
    grep -E 'R64|Studio passed' "$b/$mode-test.log"
done
python3 r64/maps.py
