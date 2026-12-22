#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r107/export.sh
bash r107/inputs.sh
source r107/flags.sh
g++ -I"$apc/original" "${flags[@]}" -O2 r107/stock.cpp "${engine[@]}" -o "$b/stock"
"$b/stock" >"$b/stock.pcm"
g++ "${flags[@]}" -O2 r107/check.cpp "${engine[@]}" -o "$b/check"
test ! -e /tmp/minimidi-watch-20261219/STOP
"$b/check" >"$b/actual.csv" 2>"$b/results.txt" || { cat "$b/results.txt" >&2; exit 1; }
cat "$b/results.txt"
cmp r107/attacks.csv "$b/actual.csv"
