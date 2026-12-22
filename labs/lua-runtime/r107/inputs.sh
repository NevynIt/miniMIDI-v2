#!/usr/bin/env bash
# Read the exact R105 player, bank and dependencies without a sibling checkout.
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP
pin=64061fdd9210dfe88fb06931cbe32bf4b68a3c8a
b=build-r107
if [[ ${1:-} == --link ]]; then b=build-r107/linked; fi
mkdir -p "$b"
git -C ../.. archive "$pin:labs" \
  apc-emulator/{performance,r66/files.hpp,r68,r101,r105,web/live,web/*.js} \
  patchbay/{include,src/engine.cpp} sequencer/{include,src} \
  usb-descriptors/{pico-drive,src,r80,r50} lua-runtime/vendor/lua-5.4.8.tar.gz |tar -C "$b" -xf -
(cd "$b/apc-emulator"; bash r101/build.sh prepare)
if [[ ${1:-} == --link ]]; then exit 0; fi
mkdir -p "$b/apc-emulator/original"
cp "$b/apc-emulator/r101/player.hpp" "$b/apc-emulator/original/"
cp r107/afterglow.hpp "$b/apc-emulator/r101/"
(cd "$b/apc-emulator"; patch --batch --fuzz=0 -p1 <../../r107/r105.patch)
