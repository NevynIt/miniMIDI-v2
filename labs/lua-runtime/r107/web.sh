#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP
source r107/flags.sh
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
[[ -e $apc/r101/afterglow.hpp ]] || bash r107/inputs.sh
cmp r107/afterglow.hpp "$apc/r101/afterglow.hpp"
em++ "${flags[@]}" -O3 r107/browser.cpp "${engine[@]}" \
 --no-entry -sMODULARIZE=1 -sEXPORT_NAME=Afterglow -sSINGLE_FILE=1 -sFILESYSTEM=0 \
 -sENVIRONMENT=web,node -sSTACK_SIZE=393216 -sEXPORTED_RUNTIME_METHODS=HEAP16 \
 -o "$b/afterglow.js"
