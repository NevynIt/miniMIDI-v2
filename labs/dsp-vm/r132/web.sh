#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
source r132/flags.sh
stop_check
if [[ ${1:-} != --prepared ]]; then bash r132/pack.sh; fi
(cd "$out" && sha256sum -c ../r132/results/pack.sha256)
python3 r132/score.py
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
mkdir -p "$out/web"
objs=()
for src in "$fat"/{ff,ffunicode}.c "$tls"/library/{sha256,platform_util}.c; do
    obj="$out/web/$(basename "$src" .c).o"
    emcc -I"$tls/include" -I"$fat" -O3 -c "$src" -o "$obj"
    objs+=("$obj")
done
stop_check
em++ "${cpp[@]}" "${inc[@]}" -sSTANDALONE_WASM=1 -sFILESYSTEM=0 --no-entry \
    -sSTACK_SIZE=131072 -sINITIAL_MEMORY=8388608 r132/{web,fixed,flash,snapshot}.cpp r133/web.cpp "${objs[@]}" -o "$out/atlas.wasm"
node -e 'const fs=require("fs"), m=new WebAssembly.Module(fs.readFileSync("build-r132/atlas.wasm"));console.log(WebAssembly.Module.imports(m));'
