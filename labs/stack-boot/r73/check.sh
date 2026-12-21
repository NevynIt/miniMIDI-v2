#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
bash build.sh
python3 -B test_frames.py
python3 -B verify.py | diff -u results/times.json -
