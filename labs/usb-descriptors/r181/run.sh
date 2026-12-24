#!/bin/bash
set -eu
a=${1:-/mnt/data/Crossing-1.5/R178}
d=${2:-/mnt/data/Crossing-1.5/R181}
mkdir -p build/r181
python3 r181/build.py "$a" "$d"
python3 r181/check.py "$a" "$d"
export CHROME=${CHROME:-/opt/playwright/chromium-1161/chrome-linux/chrome}
node build/r181/test.cjs "$d" "$a"
