#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r128/prepare.sh
source r128/flags.sh
g++ -O3 "${flags[@]}" -DAPC_REED_COLOUR ${EXTRA:-} r128/check.cpp "${live[@]}" -o build-r128/check
ulimit -c 0
build-r128/check
