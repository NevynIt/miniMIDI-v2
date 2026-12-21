#!/usr/bin/env bash
# Run from this lab. Keep evidence and compiler intermediates outside the tree.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
echo "Build and results in $work"
for script in compile card native; do
    bash "r90/$script.sh" "$work"
done
for output in generated.js fatfs.js; do
    cmp "$work/$output" "r90/$output"
done
node r90/check.mjs "$work"
node r90/pack.mjs minimal "$work/REED"
mv "$work/REED" "$work/NIGHT KEYS"
node r90/pack.mjs verify "$work/NIGHT KEYS"
node r90/pack.mjs full "$work/REED"
cmp "$work/replay.json" r90/results/replay.json
cmp "$work/state.json" r90/results/state.json
if [[ ${1:-} == --links ]]; then
    bash r90/link.sh "$work"
    cmp "$work/link/results/links.csv" r90/results/links.csv
fi
