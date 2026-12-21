#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r119/prepare.sh
source r119/flags.sh
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
em++ -std=c++20 "${flags[@]}" -O3 -sSTANDALONE_WASM=1 -sFILESYSTEM=0 --no-entry \
    -sSTACK_SIZE=131072 -sINITIAL_MEMORY=12582912 r119/web.cpp "${live[@]}" -o build-r119/r119.wasm
