#!/usr/bin/env bash
# Run in a clean Git checkout with the Labs toolchain. Output goes to build/site.
set -euo pipefail
cd "$(dirname "$0")/../.."
export PATH="/usr/local/bin:/usr/bin:$PATH:/opt/emsdk/upstream/emscripten"

(cd labs/dsp-vm && bash tools/web.sh)
(
    cd labs/sequencer
    make -j2 build/r24/player.js build/r25/print.wasm build/r92/memory.js
    make r83-trace
    make web
    bash r192/build.sh
    python3 r192/bundle.py
)
(cd labs/patchbay && bash tools/web.sh)
(
    cd labs/lua-runtime
    bash r93/prepare.sh
    emcmake cmake -G Ninja -B build-r69/wasm -DMM_R69=ON -DMM_DSP=OFF -DCMAKE_BUILD_TYPE=Release
    emcmake cmake -G Ninja -B build-r86/wasm -DCMAKE_BUILD_TYPE=Release -DMM_R86=ON -DMM_LUA=ON -DMM_R69=ON
    emcmake cmake -G Ninja -B build-r93/wasm -DCMAKE_BUILD_TYPE=Release -DMM_R93=ON -DMM_R69=ON -DMM_R86=ON
    make web JOBS=3
)
(cd labs/audio-buffers && bash build-web.sh)
(cd labs/apc-emulator && make surfaces sampled web/r85/trial.js live r101-web)
(cd labs/apc-emulator && bash r157/build.sh web)
(cd labs/virtual-rig && make assets stack rehearsal patch-views)
(
    cd labs/virtual-rig/r164
    bash check.sh web
    python3 web/bundle.py
    node web/test.cjs
)
bash docs/showcase/package.sh
