#!/bin/bash
# Offline only. Regenerate pinned inputs, build, and check recorded and synthetic traces.
set -euo pipefail
cd "$(dirname "$0")/.."
for s in /tmp/minimidi*/STOP;do test ! -e "$s" && test ! -L "$s" || exit 125;done
mkdir -p build/r71
bash r67/check.sh >build/r71/earlier.log
bash r71/build.sh
python3 -B r71/run.py
python3 -B r71/check.py
python3 -B r71/loopback.py
