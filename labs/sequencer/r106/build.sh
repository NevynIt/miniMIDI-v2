#!/usr/bin/env bash
# Run from labs/sequencer. Inputs come only from the named local Git pins.
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="$PATH:${EMS:-/opt/emsdk/upstream/emscripten}"
for profile in r105 r101; do
  out=build/r106/$profile
  bash r106/pin.sh "$profile"
  apc=$out/apc-emulator
  flags=(-std=c++20 -O3 -Wall -Wextra -Werror -fno-exceptions -fno-rtti
    -Iinclude -I"$apc" -I"$out" -I"$apc/build/r101" -I"$out/patchbay/include"
    -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1)
  if [[ $profile == r105 ]]; then flags+=(-DAPC_R105=1); fi
  files=(r106/render.cpp src/{editor,player,transport,record}.cpp "$out/patchbay/src/engine.cpp")
  "${CXX:-g++}" "${flags[@]}" "${files[@]}" -o "$out/run"
  if [[ ${1:-} == quick ]]; then exit; fi
  em++ "${flags[@]}" "${files[@]}" --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createLive \
    -sFILESYSTEM=0 -sSINGLE_FILE=1 -sENVIRONMENT=web,node -sSTACK_SIZE=524288 \
    -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAP16 -sASSERTIONS=1 -o "$out/live.js"
  if [[ ${1:-} == sanitize ]]; then
    "${CXX:-g++}" "${flags[@]}" "${files[@]}" -O1 -g -no-pie -fsanitize=address,undefined \
      -fno-sanitize-recover=all -fno-omit-frame-pointer -o "$out/sanitize"
  fi
done
