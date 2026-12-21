#!/usr/bin/env bash
# Compile and link only the WeAct example. Nothing is installed or flashed.
set -euo pipefail
cd "$(dirname "$0")/.."
here=$PWD/r97
apc=$PWD/build/r97/base/labs/apc-emulator
cd "$apc"
mkdir -p performance/r97
cp "$here"/{speaker.hpp,weact.hpp,live.hpp,mono.pio} performance/r97/
patch -s -d performance -p1 < "$here/apc.patch"
# The unmodified packer embeds the stock APC player on its USB drive.
bash performance/build.sh web
sed 's/for board in weact_r80 pico2 pico; do/for board in weact_r80; do/' \
  performance/pico.sh > performance/weact97.sh
bash performance/weact97.sh
