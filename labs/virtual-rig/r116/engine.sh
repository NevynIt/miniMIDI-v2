#!/usr/bin/env bash
# Extract only completed sources, never another lab's working directory.
set -euo pipefail
cd "$(dirname "$0")/.."
repo=${STAGE_GIT:-$(git rev-parse --show-toplevel)}
dest=$PWD/build/r116
src=$dest/input
mkdir -p "$src"
git -C "$repo" archive 3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433 \
  labs/apc-emulator/{performance,r101,r66/files.hpp,r68/drums.hpp,web/apc-key-25.js} \
  labs/patchbay/{include,src} labs/sequencer/{include,src} \
  labs/lua-runtime/vendor/lua-5.4.8.tar.gz | tar -xf - -C "$src"
git -C "$repo" archive 2fa0285b18d96fb6adcecb045dfd9ec2a7769eb1 \
  labs/patchbay/r100/{r101.patch,sessions.hpp} | tar -xf - -C "$src"
git -C "$repo" archive 8824ebaa0cff82977492cdd221e902de4811f230 labs/patchbay/r117/{rack,mix}.hpp | tar -xf - -C "$src"
git -C "$repo" archive a651c54991da2cf1c18c10dcb07f8627369f1658 labs/audio-buffers/r120/{adapter,control,wire}.hpp | tar -xf - -C "$src"
git -C "$repo" archive a1457522b30fe1f3f12ef38b5ea24832a5b68085 labs/dsp-vm/r119/workers.hpp | tar -xf - -C "$src"
git -C "$repo" archive 8a8442ca1966dc7cedb05a8a21ad9bc758585af6 labs/lua-runtime/r118/{console.hpp,client.mjs,serial.mjs} | tar -xf - -C "$src"
bridge=$PWD/r116/player.cpp
cd "$src/labs/apc-emulator"
cp ../patchbay/r100/sessions.hpp r101/
patch -s -p1 < ../patchbay/r100/r101.patch
bash r101/build.sh prepare
args=(-std=c++20 -O3 -I. -Iperformance -I../lua-runtime/r118 -Ibuild/r101 -I../patchbay/include -I../sequencer/include
  -I../patchbay/r117 -I../audio-buffers/r120 -I../dsp-vm/r119
  -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti
  "$bridge" ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp)
"${EMXX:-/opt/emsdk/upstream/emscripten/em++}" "${args[@]}" \
  --no-entry -sMODULARIZE=1 -sEXPORT_NAME=StagePlayer -sSINGLE_FILE=1 -sFILESYSTEM=0 \
  -sENVIRONMENT=web,node -sSTACK_SIZE=393216 -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAP16,ccall \
  -o "$dest/player.js"
