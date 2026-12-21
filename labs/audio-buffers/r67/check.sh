#!/bin/bash
# Replay only. This command never opens the probe.
set -euo pipefail
cd "$(dirname "$0")/.."
bash r67/upstream.sh
bash r67/build.sh sim
python3 -B r67/analyze.py
