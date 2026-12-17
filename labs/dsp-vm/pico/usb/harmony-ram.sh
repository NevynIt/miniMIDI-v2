#!/usr/bin/env bash
# Hardware access. Use only on the assigned RP2040 bench with audio clients closed.
set -euo pipefail
cd "$(dirname "$0")/../.."
tools/boards.sh --ram
mkdir -p build-harmony/host
cp ../usb-descriptors/host/{deploy,console}.py build-harmony/host/
patch -s -d build-harmony -p1 <pico/usb/ram.patch
PYTHONPATH=build-harmony/host python3 - <<'PY'
from console import Console
with Console() as c:
    if c.board["port"] != "3-1" or c.send("status")["streams"]:
        raise SystemExit("Expected the idle lab target")
PY
deploy() { python3 build-harmony/host/deploy.py --ram "$@"; }
deploy build-harmony/pico-ram/mm_usb.uf2
trap 'deploy --reset' EXIT
sleep 2
python3 pico/usb/harmony_bench.py build-harmony/recordings "$@"
