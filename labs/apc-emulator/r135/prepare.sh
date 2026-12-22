#!/usr/bin/env bash
# Rebuild from finished, public fixtures only, without looking at mounted volumes.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e $stop && ! -L $stop ]]
out="$PWD/build/r135"
mkdir -p "$out"
extract() { git -C ../.. archive "$@" | tar xm -C "$out"; }
extract a26b3941703abfce9aa8b159f024fb93729b49cc labs/mmedia/{LICENSE,src/indexer.js,src/samples.js,r46}
extract cc62abd4e3570e697a7b863bfad7236e15c632cf labs/dsp-vm/sampler/{player,crc}.hpp
mkdir -p "$out/raw"
git -C ../.. archive 8894d7718588637fb43dfe525c7c8ad0e3aa0b01 labs/mmedia/{r134,src/samples.js,LICENSE} | tar xm -C "$out/raw"
if [[ ! -d "$out/R134-Lab" ]]; then node "$out/raw/labs/mmedia/r134/fallback.mjs" "$out/R134-Lab"; fi
(cd "$out/R134-Lab" && sha256sum -c SHA256SUMS --quiet)
cmp "$out/labs/mmedia/LICENSE" web/r135/LICENSE.txt
if [[ ! -d "$out/NIGHT 8" ]]; then node "$out/labs/mmedia/r46/pack.mjs" build "$out/NIGHT 8"; fi
node "$out/labs/mmedia/r46/pack.mjs" verify "$out/NIGHT 8"
node r135/fixtures.mjs
[[ ! -e $stop && ! -L $stop ]]
bash r101/build.sh prepare
