#!/usr/bin/env bash
# Replay and verify on the host. This script never opens a device.
set -euo pipefail
cd "$(dirname "$0")/.."
bash r36/build.sh
python3 -B r36/session.py
R36_PINNED=1 bash r36/build.sh --fast
R36_PINNED=1 python3 -B r36/session.py
python3 -B r36/evidence.py
