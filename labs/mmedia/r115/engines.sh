#!/usr/bin/env bash
# Extract only the published sources to an empty staging directory.
set -euo pipefail
cd "$(dirname "$0")/../../.."
out=$(realpath "$1")
mkdir "$out/source"
apc=3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433
git archive "$apc" labs/apc-emulator/{performance,web/live,web/r101,web/example.css,web/apc-key-25.js,web/preview.js,r101,r66,r68,GRIDPICO-LICENSE} \
  labs/{patchbay,sequencer}/{include,src} labs/lua-runtime/vendor/lua-5.4.8.tar.gz |
  tar xf - -C "$out/source"
source=$PWD/labs/mmedia/r115
cd "$out/source/labs/apc-emulator"
cmp r101/r99/BANK.BIN "$source/../r98/flash/BANK.BIN"
cmp GRIDPICO-LICENSE "$source/../LICENSE"
bash r101/web.sh
flags=(-std=c++20 -I. -Ibuild/r101 -I../patchbay/include -I../sequencer/include
       -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti)
sources=("$source/alpha.cpp" ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp)
em=/opt/emsdk/upstream/emscripten/em++
"$em" "${flags[@]}" -O3 -DNDEBUG "${sources[@]}" --no-entry -sSTANDALONE_WASM \
  -sSTACK_SIZE=393216 -sINITIAL_MEMORY=2097152 \
  -sEXPORTED_FUNCTIONS=_prepare,_message,_tick,_strikes,_dropped -o "$out/alpha.wasm"
{
  echo '// Generated from alpha.cpp and APC R101 by r115/engines.sh.'
  printf 'export default "'
  base64 -w0 "$out/alpha.wasm"
  echo '";'
} > "$out/alpha.js"
# The real APC simulator keeps the producer's web player, presets and UI.
bash performance/build.sh web
cp build/live/APC-Live.html "$out/live.html"
g++ "${flags[@]}" -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie \
  "${sources[@]}" -o "$out/native"
