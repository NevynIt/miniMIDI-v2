#!/usr/bin/env bash
set -eo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP && test ! -L /tmp/minimidi-watch-20261219/STOP || exit 1
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
mkdir -p build-r70
em++ -std=c++20 -Wall -Wextra -Werror -O3 r70/web.cpp --no-entry -sFILESYSTEM=0 \
    -sSINGLE_FILE=1 -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORTED_RUNTIME_METHODS=UTF8ToString \
    -sENVIRONMENT=web,node -o build-r70/r70.mjs
