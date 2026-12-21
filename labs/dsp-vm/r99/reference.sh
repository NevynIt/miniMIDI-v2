#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
ulimit -c 0
bash r99/web.sh
source r99/flags.sh
g++ "${flags[@]}" -Ibuild-r99 -O3 r99/concert.cpp "${stock[@]}" -o build-r99/concert
build-r99/concert
cat build-r99/{render,host}.csv
node r99/parity.mjs
for result in score render; do
  cmp "build-r99/$result.csv" "r99/results/$result.csv"
done
bash r99/cost.sh
