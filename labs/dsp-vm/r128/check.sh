#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r128/prepare.sh
source r128/flags.sh
g++ -O3 "${flags[@]}" -DAPC_REED_COLOUR ${EXTRA:-} r128/{check,proof}.cpp "${live[@]}" -o build-r128/check
ulimit -c 0
build-r128/check
cmp build-r128/render.csv r128/results/render.csv
cmp build-r128/envelopes.csv r128/results/envelopes.csv
cmp build-r128/partials.csv r128/results/partials.csv
cat build-r128/{partials,time}.csv
