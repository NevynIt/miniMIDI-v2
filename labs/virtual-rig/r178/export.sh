#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
dst=${1:?destination}
mkdir -p "$dst/android"
dst=$(realpath "$dst")
git -C ../../.. archive 121a2e1a6ea77d1d3e49c4926d4a2a26d7cf8838:labs/android/r170 | tar -x -C "$dst/android"
cp *.py *.hpp *.java *.inc *.cpp *.cjs *.sh *.txt README.md "$dst/"
cp ../../../LICENSE "$dst/"
cp /mnt/data/Crossing-1.5/R179/CROSS15.BIN "$dst/"
cd "$dst"
bash regenerate.sh
