#!/bin/bash
# Optional independent board-data audit with the retained R147 build inputs.
set -euo pipefail
z=${ZERO_WORK:-/mnt/data/zero-work}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for board in bcm2708-rpi-zero bcm2710-rpi-zero-2-w; do
    "$z/tools/usr/bin/mcopy" -i "$z/base.img@@8388608" "::$board.dtb" "$tmp/"
done
python3 "$(dirname "$0")/pincheck.py" "$tmp"/*.dtb "$z/kit/screen.py"
