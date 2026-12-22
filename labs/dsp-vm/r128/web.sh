#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r128/prepare.sh
source r128/flags.sh
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
em++ -O3 "${flags[@]}" -DAPC_REED_COLOUR -sSTANDALONE_WASM=1 -sFILESYSTEM=0 --no-entry \
    -sSTACK_SIZE=131072 -sINITIAL_MEMORY=8388608 r128/web.cpp "${live[@]}" -o build-r128/pulse.wasm
