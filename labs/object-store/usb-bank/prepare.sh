#!/usr/bin/env bash
# Offline only. Pinned application snapshots and USB dependencies, no flashing.
set -euo pipefail
cd "$(dirname "$0")"
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop" && test ! -L "$stop"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export SOURCE_DATE_EPOCH=1797811200
b=$(realpath "$1")
mkdir "$b/source"
git -C ../../.. archive 64061fdd9210 labs/apc-emulator/{performance,web/live,web/preview.js,web/apc-key-25.js,r66/files.hpp,r68/drums.hpp,r101,r105} \
 labs/patchbay/{include,src/engine.cpp} labs/sequencer/{include,src} \
 labs/lua-runtime/vendor/lua-5.4.8.tar.gz labs/usb-descriptors/{pico-drive,r50/tusb_config.h,r80/weact_r80.h,src} | tar -xf - -C "$b/source"
git -C ../../.. archive 025cbda2b334 labs/usb-descriptors/{r96,r79/fixtures.hpp,r79/fixtures.py,usb-host} \
 labs/probe-hub/docs/results/native.log labs/object-store/r34/discovery.txt | tar -xf - -C "$b/source"
git -C ../../.. archive afd6c8664313 labs/mmedia/r98/{mmb1.hpp,stage,flash} | tar -xf - -C "$b/source"
cd "$b/source/labs/apc-emulator"
cmp ../mmedia/r98/mmb1.hpp r101/r99/mmb1.hpp
cmp ../mmedia/r98/flash/BANK.BIN r101/r99/BANK.BIN
bash r105/build.sh
cd ../usb-descriptors
mkdir -p build
cp ../apc-emulator/build/r101/profile build/
python3 r79/fixtures.py > build/captures.inc
