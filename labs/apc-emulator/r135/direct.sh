#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ ${1:-} != fast ]]; then bash r135/prepare.sh; fi
source r135/flags.sh
g++ -O2 "${flags[@]}" "${direct[@]}" r135/direct.cpp "${stock[@]}" -o build/r135/raw_test
stdbuf -oL build/r135/raw_test
