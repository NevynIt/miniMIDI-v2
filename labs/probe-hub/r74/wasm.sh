#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP || exit 125
mkdir -p build/r74
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
common=(-std=c++17 -O2 -UNDEBUG -DHUB_FOUR -Isrc src/dap.cpp src/core.cpp -sASSERTIONS=1)
em++ "${common[@]}" r74/check.cpp -sENVIRONMENT=node -o build/r74/check.js
node build/r74/check.js
test ! -e /tmp/minimidi-watch-20261219/STOP || exit 125
em++ "${common[@]}" r74/rig.cpp --no-entry -sENVIRONMENT=web -sMODULARIZE=1 -sEXPORT_NAME=FourHub \
    -sFILESYSTEM=0 -sSINGLE_FILE=1 -sEXPORTED_FUNCTIONS=_act,_uid,_readout \
    -sEXPORTED_RUNTIME_METHODS=cwrap -o build/r74/rig.js
