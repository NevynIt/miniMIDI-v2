#!/usr/bin/env bash
# No network, board or user files. All media and renders are disposable.
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
out="$work/reference"
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
bash r142/board.sh "$out"
bash r142/link.sh "$out" >"$work/links"
tail -16 "$work/links" >"$work/links.txt"
cmp r142/links.txt "$work/links.txt"
cat "$work/links.txt"
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
bash r142/wasm.sh >"$work/reader.js"
cmp r142/reader.js "$work/reader.js"
python3 - "$out/labs/object-store/r138/results/sd.csv" <<'PY'
import csv,json,sys
with open(sys.argv[1]) as f:
    trace = [int(x["us"]) for x in csv.DictReader(f) if x["load"]=="1" and x["op"]=="cold" and x["bytes"]=="2048" and x["error"]=="0"]
assert len(trace)==256 and trace==json.load(open("r142/sd.json"))
PY
flags=(-std=c++17 -DR134_SMALL -DR14 -DR12_PAGES=8 -Wall -Wextra -Werror -I"$out/labs/dsp-vm" -I"$out/labs/mmedia/r134")
g++ "${flags[@]}" -O2 r142/test.cpp -o "$work/test"
g++ "${flags[@]}" -O1 -g -fsanitize=address,undefined -no-pie -fno-sanitize-recover=all r142/selected.cpp -o "$work/selected"
node r142/fidelity.mjs >"$work/fidelity.txt"
cmp r142/fidelity.txt "$work/fidelity.txt"
node r142/check.mjs "$work/comparison" >"$work/results.txt"
cmp r142/results.txt "$work/results.txt"
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
cd "$work/comparison"
while read -r name path ordinal spacing highest down mono; do
  "$work/selected" Preview "in/$path" "$ordinal" "out$name" "$spacing" "$highest" "$down" "$mono" 4000000
  test ! -e "out$name"
  if "$work/selected" Prepare "in/$path" "$ordinal" "out$name" "$spacing" "$highest" "$down" "$mono" 100; then exit 1; fi
  test ! -e "out$name"
  "$work/selected" Prepare "in/$path" "$ordinal" "out$name" "$spacing" "$highest" "$down" "$mono" 4000000
  diff -qr "$name" "out$name"
done <<'PAIRS'
Dusk Light.sf2 2 12 24 0 0
DuskDSCopy Dusk.dspreset 0 12 24 0 0
T16 Tide.dspreset 0 12 24 0 0
Dense Tide.dspreset 0 6 24 0 0
Small Tide.dspreset 0 12 24 2 1
Switch Light.sf2 1 12 24 0 0
Lantern Light.sf2 3 12 24 0 0
Articulation Layers.dspreset 0 12 24 0 0
PAIRS
"$work/test"
