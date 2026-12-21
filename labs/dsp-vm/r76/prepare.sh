#!/usr/bin/env bash
# Generate the portable originals from the completed, shareable R46 snapshot.
set -euo pipefail
cd "$(dirname "$0")/.."
running() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
running
bash r64/prepare.sh
source r64/flags.sh
out="$PWD/build-r76"
mkdir -p "$out"/{results,pack}
git -C ../.. archive a26b3941703abfce9aa8b159f024fb93729b49cc labs/mmedia/{LICENSE,src/indexer.js,src/samples.js,r46} | tar xm -C "$out/pack"
builder="$out/pack/labs/mmedia/r46/pack.mjs"
if [[ ! -d "$out/NIGHT 8" ]]; then node "$builder" build "$out/NIGHT 8"; fi
node "$builder" verify "$out/NIGHT 8"
running
g++ "${flags[@]}" -O2 sampler/freeze.cpp "$b/packer/libdsp.a" -o "$out/freeze"
"$out/freeze" <studio/ember.dsp > "$out/ember.inc"
python3 r76/pack.py
python3 r76/scores.py
