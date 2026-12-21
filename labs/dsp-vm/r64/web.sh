#!/usr/bin/env bash
set -eo pipefail
cd "$(dirname "$0")/.."
bash r64/prepare.sh
source r64/flags.sh
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
em++ "${flags[@]}" -O3 "${sources[@]}" r64/web.cpp --no-entry -sFILESYSTEM=0 \
    -sSTACK_SIZE=524288 -sSINGLE_FILE=1 -sMODULARIZE=1 -sEXPORT_ES6=1 \
    -sEXPORTED_RUNTIME_METHODS=HEAP16 -sENVIRONMENT=web,node -o "$b/r64.mjs"
