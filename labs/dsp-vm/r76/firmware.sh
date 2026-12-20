#!/usr/bin/env bash
# Full Studio links in scratch storage only.
set -euo pipefail
cd "$(dirname "$0")/.."
b="$PWD/build-r76"
source tools/studio-trial.sh
if [[ ${1:-} != --variant ]]; then
    bash r76/prepare.sh
    build_stock_studio
fi
require_running
python3 r76/overlay.py
build_studio_image night
require_running
make -C "$u" test-studio > "$b/integrated.log" 2>&1
grep -E 'R76|Studio passed' "$b/integrated.log"
python3 r76/maps.py
