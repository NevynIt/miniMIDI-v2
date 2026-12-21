#!/usr/bin/env bash
# R97 offline only. A complete build followed by a pin model, never a deployment.
set -euo pipefail
cd "$(dirname "$0")/.."
checkpoint() {
    if [[ -e /tmp/minimidi-watch-20261219/STOP ]]; then echo "STOP" >&2; exit 1; fi
}
checkpoint
bash r97/stage.sh
checkpoint
bash r97/native.sh
python3 -B r97/replay.py "$@"
checkpoint
bash r97/weact.sh
checkpoint
python3 -B r97/wire.py
