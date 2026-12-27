#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
z=${CIRCUIT:-/mnt/data/Circuit}
(cd "$z" && sha256sum -c -) < r198/inputs.sha256
b=build/r198
mkdir -p "$b" r198/site
tar xf "$z/R192/source.tar" -C "$b"
bash "$b/labs/sequencer/r192/build.sh"
sed '/for (int f = 0; f < 96000/,$d' "$z/R194/synth.cpp" > "$b/voice.cpp"
grep -q 'seed = 1' "$b/voice.cpp"
cat r198/live.inc >> "$b/voice.cpp"
rt=$z/R194/runtime
/opt/emsdk/upstream/emscripten/em++ -O3 -ffp-contract=off -std=c++20 -I"$rt" "$b/voice.cpp" "$rt/engine.cpp" --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_input,_play,_note,_next -o "$b/voice.wasm"
python3 r198/pack.py "$z"
