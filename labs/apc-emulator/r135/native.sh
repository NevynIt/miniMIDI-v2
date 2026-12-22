#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ ${1:-} != fast ]]; then bash r135/prepare.sh; fi
source r135/flags.sh
out=build/r135
g++ -O2 "${flags[@]}" r135/replay.cpp "${stock[@]}" -o "$out/replay"
stdbuf -oL "$out/replay" "$out/replay.json" | tee "$out/results.txt"
cp "$out/replay.json" web/r135/replay.json
