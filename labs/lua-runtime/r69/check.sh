#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="$PATH:/opt/emsdk/upstream/emscripten"
bash r69/prepare.sh
for arch in native wasm; do
  dir=build-r69/$arch
  prefix=()
  if [[ $arch == wasm ]];then prefix=(emcmake);fi
  "${prefix[@]}" cmake -G Ninja -S . -B "$dir" -DMM_R69=ON -DMM_DSP=OFF -DCMAKE_BUILD_TYPE=Release
  cmake --build "$dir" --target rehearsal -j6
  if [[ $arch == native ]];then "$dir/rehearsal" >build-r69/transcript.txt
  else node -e "require('./$dir/rehearsal.js')()" | cmp - build-r69/transcript.txt;fi
done
python3 r69/compare.py
cmp build-r69/transcript.txt r69/transcript.txt
