#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
(cd /mnt/data/Firmware;sha256sum --quiet -c "$OLDPWD/pins";for i in 271 275 276 282; do (cd R$i; sha256sum --quiet -c SHA256SUMS);done)
export PYTHONPATH=/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools
bash build.sh
python3 -B image.py
cmp corrected.bin build/payload.bin
python3 -B simulate.py
cmp report.json build/report.json
python3 -B safety.py
python3 -B verify.py idle peer mixed
