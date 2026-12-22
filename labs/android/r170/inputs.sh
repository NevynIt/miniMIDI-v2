#!/bin/bash
# Release archives already contain deps/. Otherwise extract only the pinned inputs.
set -euo pipefail
cd "$(dirname "$0")"
if [ ! -e deps/manifest ]; then
  root=$(git rev-parse --show-toplevel)
  src=${PARITY:-/mnt/data/miniMIDI-parity}
  mkdir -p deps
  git -C "$root" archive 1b2d4337a27f7948a8b3abcedb1964254c9f8c37:labs/virtual-rig/r164 runtime reference results |tar -x -C deps
  git -C "$root" archive c9a3cf9373e51b48a79682421df1964b60852746:labs/apc-emulator/pocket apc-key-25.js controller.cjs legacy.js app/assets/NDK-libcxx.txt |tar -x -C deps
  git -C "$root" archive 8cd0528288160efd208dc3224f836f8e8f74dd8f:docs one-minimidi.md build-record.md |tar -x -C deps
  cp -r "$src"/R161/deps/labs/{mmedia,dsp-vm} deps/
  cp "$src"/R161/{imports.hpp,projects/Full.mmp} "$src"/R164/bin/check.wasm deps/
  cp inputs.sha256 deps/manifest
fi
(cd deps && sha256sum -c --quiet ../inputs.sha256 && head -4 results/baseline.sha256|sha256sum -c)
