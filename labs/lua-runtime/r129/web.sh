#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP
source r129/flags.sh
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
em++ "${flags[@]}" -O3 r129/browser.cpp "${engine[@]}" \
 --no-entry -sMODULARIZE=1 -sEXPORT_NAME=MotionLab -sSINGLE_FILE=1 -sFILESYSTEM=0 \
 -sENVIRONMENT=web,node -sSTACK_SIZE=393216 -sEXPORTED_RUNTIME_METHODS=HEAP16,HEAPU8 \
 -o "$b/motion.js"
