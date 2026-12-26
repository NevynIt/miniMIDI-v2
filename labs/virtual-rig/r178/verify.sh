#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
node test.cjs
python3 native.py
./small
./packtest CROSS15.BIN
python3 touch.py
node touch.cjs
