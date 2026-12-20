#!/usr/bin/env bash
# Run from labs/dsp-vm. Set PYTHONPATH to an offline Unicorn installation if needed.
set -euo pipefail
cd "$(dirname "$0")/.."
stop() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
stop
python3 -B -c 'import unicorn; print("Arm emulation", unicorn.__version__)'
bash r35/build.sh
stop
python3 -B r35/check.py
stop
bash r35/combined.sh
stop
python3 -B r35/unified.py
for path in r35/results/*; do
    cmp "$path" "build-r35/results/${path##*/}"
done
echo "All R35 fixtures reproduced"
