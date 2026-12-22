#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/build"
test ! -e /tmp/minimidi-watch-20261219/STOP
source /opt/emsdk/emsdk_env.sh >/dev/null
source r119/flags.sh
em++ -std=c++20 -O3 "${flags[@]}" -I../../r104 ../sim.cpp "${live[@]}" \
    -sSTANDALONE_WASM --no-entry -sEXPORTED_FUNCTIONS=_control,_advance,_start,_malloc -o quartet.wasm
node -e 'let m=new WebAssembly.Module(require("fs").readFileSync("quartet.wasm"));console.log(WebAssembly.Module.imports(m))'
