#!/usr/bin/env bash
# Full links and test-only cold bank selection. No deployment.
set -euo pipefail
cd "$(dirname "$0")/.."
b="$PWD/build-r82"
source tools/studio-trial.sh
bash r64/prepare.sh
build_stock_studio
require_running
# Keep the normal Studio hot-file overrides for the R64 comparison. Also
# link both images with vm, native and rack at the board trial's -Os.
config="$u/engine/duet/engine.cmake"
grep -q 'COMPILE_OPTIONS -O3)' "$config"
sed -i 's/COMPILE_OPTIONS -O3)/COMPILE_OPTIONS -Os)/' "$config"
build_studio_image stock-os
python3 r82/studio.py
build_studio_image combined-os
git show 68a258cb8d291e708386e02ea72895a77140dd26:labs/usb-descriptors/engine/duet/engine.cmake > "$config"
build_studio_image combined
require_running
make -C "$u" test-studio > "$b/integrated.log" 2>&1
grep -E 'R82|Studio passed' "$b/integrated.log"
python3 r82/maps.py
