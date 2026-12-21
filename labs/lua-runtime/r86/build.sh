#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop"
bash r86/prepare.sh
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
for profile in host bare wasm; do
  test ! -e "$stop"
  options=(-DMM_LUA=ON -DMM_R69=ON)
  prefix=()
  if [[ $profile == bare ]]; then options=(-DMM_LUA=OFF -DMM_R69=OFF); fi
  if [[ $profile == wasm ]]; then prefix=(emcmake); fi
  dir=build-r86/$profile
  "${prefix[@]}" cmake -G Ninja -S . -B "$dir" -DCMAKE_BUILD_TYPE=Release -DMM_R86=ON "${options[@]}"
  cmake --build "$dir" --target surfaces -j5
done
cmake --build build-r86/host --target surface-rescue -j4
