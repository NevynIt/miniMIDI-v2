#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
bash build.sh
python3 -B check.py | diff -u results/cases.json -
