#!/usr/bin/env bash
set -eo pipefail
cd "$(dirname "$0")/.."
if [[ ${1:-} != --prepared ]]; then bash r76/prepare.sh; fi
test ! -e /tmp/minimidi-watch-20261219/STOP && test ! -L /tmp/minimidi-watch-20261219/STOP || exit 1
source r64/flags.sh
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
em++ "${flags[@]}" -Ibuild-r76 -O3 -fno-exceptions -fno-rtti -sSTANDALONE_WASM=1 -sFILESYSTEM=0 \
    --no-entry -sSTACK_SIZE=65536 -sINITIAL_MEMORY=2097152 r76/web.cpp "$b/native.cpp" "$b/vm.cpp" -o build-r76/r76.wasm
