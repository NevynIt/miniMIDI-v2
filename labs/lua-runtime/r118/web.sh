#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP
source r118/flags.sh
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
[[ -e $b/kit_roles.inc ]] || bash r118/inputs.sh
mkdir -p "$b/obj"
src=("$b"/lua-5.4.8/src/*.c)
for c in "${src[@]}"; do
  case "${c##*/}" in lua.c|luac.c|l*lib.c|linit.c|loadlib.c) continue;; esac
  # lauxlib defines the Lua C auxiliary interface.
  echo "$c"
done | xargs -P 4 -n1 bash -c 'o=build-r118/obj/$(basename "$1" .c).o; if [[ "$1" -nt $o ]]; then emcc -Oz -DLUAI_MAXCCALLS=40 -c "$1" -o "$o"; fi' _
emcc -Oz -DLUAI_MAXCCALLS=40 -c "$b/lua-5.4.8/src/lauxlib.c" -o "$b/obj/lauxlib.o"
test ! -e /tmp/minimidi-watch-20261219/STOP
em++ "${flags[@]}" -O3 -I"$b/lua-5.4.8/src" r118/browser.cpp "${engine[@]}" "$b"/obj/*.o \
 --no-entry -sMODULARIZE=1 -sEXPORT_NAME=AlphaConsole -sSINGLE_FILE=1 -sFILESYSTEM=0 \
 -sENVIRONMENT=web,node -sSTACK_SIZE=393216 -sEXPORTED_RUNTIME_METHODS=cwrap,HEAP16,HEAPU8 \
 -o "$b/console.js"
