#!/usr/bin/env bash
# Extract only the published protocol from the shared Git object store.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop" && test ! -L "$stop" || exit 1
rev=a651c54991da2cf1c18c10dcb07f8627369f1658
mkdir -p build/r127
git -C ../.. archive "$rev" labs/audio-buffers/r120/{adapter.hpp,wire.hpp,ring.hpp,control.hpp,pico.hpp,r9.pio,drift.hpp,MAP.md,PANEL.md,vectors.cpp,results/signed.bin} |
  tar -xf - -C build/r127 --strip-components=2
