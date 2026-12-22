#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=$1
out=$d/${2:-asan}
flags=(-std=c++17 -Os -Wall -Wextra -Werror -I"$d/labs/patchbay" -I"$d/labs/sequencer" -Iruntime)
c++ "${flags[@]}" exchange.cpp -o "$out/exchange"
/opt/emsdk/upstream/emscripten/em++ "${flags[@]}" exchange.cpp --no-entry -sMODULARIZE -sSINGLE_FILE -sEXPORTED_FUNCTIONS=_start,_result,_edit -sEXPORTED_RUNTIME_METHODS=HEAPU8 -o "$out/exchange.js"
cp exchange.cjs "$out"
run=$(mktemp -d "$out/transfer.XXXXXX")
cd "$run"
cp "$d"/sections/* "$out/USB.mmp" .
"$out/exchange"
node "$out/exchange.cjs"
"$out/exchange" verify
sha256sum Relay.mmp Return.mmp
cp Relay.mmp Return.mmp "$out"
