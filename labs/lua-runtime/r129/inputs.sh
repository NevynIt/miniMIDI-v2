#!/usr/bin/env bash
# All inputs are local immutable Git objects, extracted under this lab.
set -euo pipefail
cd "$(dirname "$0")/.."
test ! -e /tmp/minimidi-watch-20261219/STOP
b=${R129_TARGET:-build-r129}
mkdir -p "$b"
pin=b5726c0e83578aa17b03b124619f0724a7a57b75
git -C ../.. archive "$pin:labs/lua-runtime" r107/{rig.hpp,flags.sh,afterglow.hpp,r105.patch} |tar -C "$b" -xf -
git show e626a06a40151161f352c8fc2b64c59129932554:labs/lua-runtime/r93/results/trace.csv >"$b/r93.csv"
git -C ../.. archive 64061fdd9210dfe88fb06931cbe32bf4b68a3c8a:labs \
  apc-emulator/{performance,r66/files.hpp,r68,r101,r105,web/live,web/*.js} \
  patchbay/{include,src/engine.cpp} sequencer/{include,src} \
  usb-descriptors/{pico-drive,src,r80,r50} lua-runtime/vendor/lua-5.4.8.tar.gz |tar -C "$b" -xf -
cp "$b/r107/afterglow.hpp" "$b/apc-emulator/r101/"
(cd "$b/apc-emulator"; patch --batch --fuzz=0 -p1 <../r107/r105.patch; bash r101/build.sh prepare)
"$b/apc-emulator/build/live/lua-5.4.8/src/lua" -E r129/turns.lua >"$b/turns.inc"
