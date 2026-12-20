#!/usr/bin/env bash
set -eo pipefail
test ! -e /tmp/minimidi-watch-20261219/STOP
test ! -L /tmp/minimidi-watch-20261219/STOP
cd "$(dirname "$0")/.."
source r18/flags.sh
python3 r18/prepare.py
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
em++ "${flags[@]}" -O3 "${sources[@]}" r18/bridge.cpp r18/count.cpp --no-entry -sFILESYSTEM=0 \
  -sSTACK_SIZE=524288 -sSINGLE_FILE=1 -sMODULARIZE=1 -sEXPORT_NAME=R18Module \
  -sEXPORTED_RUNTIME_METHODS=ccall,UTF8ToString -sENVIRONMENT=web,node -o "$b"/r18.js
