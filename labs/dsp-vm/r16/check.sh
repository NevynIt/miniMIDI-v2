#!/usr/bin/env bash
# Offline only. No path in this test opens USB or a serial port.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ ${1:-} == --images ]]; then
    bash r16/build.sh
else
    bash r16/build.sh --host
fi
python3 -B r16/offline.py
python3 -B r16/verify.py "$@"
bash r16/sanitize.sh
