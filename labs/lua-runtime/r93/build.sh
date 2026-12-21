#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop"
bash r93/prepare.sh
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
for platform in host wasm; do
  test ! -e "$stop"
  entry=()
  if [[ $platform == wasm ]]; then entry=(emcmake); fi
  dir=build-r93/$platform
  "${entry[@]}" cmake -G Ninja -B "$dir" -DCMAKE_BUILD_TYPE=Release -DMM_R93=ON -DMM_R69=ON -DMM_R86=ON
  cmake --build "$dir" --target recall -j5
done
