#!/usr/bin/env bash
# Run only against pinned files in this checkout's Git object database.
set -euo pipefail
cd "$(dirname "$0")"
test ! -e /tmp/minimidi-watch-20261219/STOP
base=7abeff13487f99edf4a90ba75ce760a6afa2f92e
apc=3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433
usb=025cbda2b3342d026c5265fe70be98e48a357437
audio=bd415ab266b6482bb2d41e90c43be4e5b069e98a
dsp=81454abfb2fb455463564aca1fdb264067389f1a
out=$PWD/../build-r100
mkdir -p "$out/live"
extract() {
    local dir=$1 rev=$2
    shift 2
    git -C ../../.. archive "$rev" "$@" | tar xf - -C "$dir"
}
extract "$out" "$base" labs/{apc-emulator/{performance,r66/files.hpp,r68/drums.hpp},lua-runtime/vendor/lua-5.4.8.tar.gz,sequencer/{include,src}}
extract "$out" "$apc" labs/apc-emulator/r101
extract "$out/live" "$apc" labs/apc-emulator/{performance,r66/files.hpp,r68/drums.hpp,r101}
# Verify the vendored transport, sink and sample player, byte for byte.
check() {
    git -C ../../.. show "$1:labs/$2" | cmp - "$out/labs/apc-emulator/r101/$3"
}
check "$usb" usb-descriptors/r96/host.hpp r96/host.hpp
check "$audio" audio-buffers/r97/speaker.hpp r97/speaker.hpp
check "$dsp" dsp-vm/r99/player.hpp r99/player.hpp
git -C ../../.. diff --exit-code "$base" "$apc" -- labs/{apc-emulator/performance/panel.hpp,sequencer/{include,src},patchbay/{include,src}}
(cd "$out/labs/apc-emulator" && bash r101/build.sh prepare)
touch "$out/.inputs"
