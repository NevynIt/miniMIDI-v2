#!/usr/bin/env bash
# Build the same page manager with a known Arm payload as read-only data.
set -eo pipefail
test ! -e /tmp/minimidi-watch-20261219/STOP
test ! -L /tmp/minimidi-watch-20261219/STOP
cd "$(dirname "$0")/.."
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
mkdir -p build-r35
python3 -B r35/web_card.py
em++ -std=c++20 -O3 -fno-exceptions -Ibuild-r35 r35/web.cpp --no-entry -sFILESYSTEM=0 \
  -sSINGLE_FILE=1 -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,node -o build-r35/r35.js
