#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
lab=$PWD
b=$lab/build/r168
mkdir -p "$b"
pin=1b2d4337a27f7948a8b3abcedb1964254c9f8c37
if [[ -f inputs/r164.tar ]]; then
  (cd inputs && sha256sum --check SHA256SUMS)
  tar -xf inputs/r164.tar -C "$b" --strip-components=2
else
  git -C ../.. archive "$pin" labs/virtual-rig/r164 | tar -xf - -C "$b" --strip-components=2
fi
cd "$b/r164"
if [[ ${1:-} != fast ]]; then bash check.sh web; fi
source <(tail -n +3 ./flags.sh)
g++ "${flags[@]}" -Os "$lab/r168/missing.cpp" build/mm164.o -o build/missing
build/missing
sed 's/new (state) Player();/new (state) Player(studioHost());/' reference/bridge.cpp >build/studio-bridge.inc
grep -q 'Player(studioHost())' build/studio-bridge.inc
${EMXX:-/opt/emsdk/upstream/emscripten/em++} "${flags[@]}" -Os "${src[@]}" -Ibuild "$lab/r168/adapter.cpp" \
 --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sSTACK_SIZE=65536 -sINITIAL_MEMORY=4194304 \
 -sEXPORTED_FUNCTIONS=_staging,_message,_openProject,_exportProject,_connectPort,_disconnectPort,_midi,_selectSound,_command,_state,_positionOf,_paint,_renderBlock,_inspect,_edit -o build/studio.wasm
cd "$lab"
python3 r168/pack.py
