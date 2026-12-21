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
# Compile the opt-in board routing too. Always leave the staged source and
# the final reference build on isolated pins, even on a silent boot.
cp performance/pico.cpp build/live/isolated.cpp
trap 'cp build/live/isolated.cpp performance/pico.cpp' EXIT
sed -i 's/!r97::init()/!r97::init(r97::ClockPins::Verified)/' performance/pico.cpp
grep -q 'init(r97::ClockPins::Verified)' performance/pico.cpp
echo "WeAct opt-in clock routing (link test only)"
bash performance/weact97.sh
cp build/live/isolated.cpp performance/pico.cpp
trap - EXIT
echo "WeAct default isolated routing"
bash performance/weact97.sh
