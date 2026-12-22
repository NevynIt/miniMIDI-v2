#!/usr/bin/env bash
# Private offline link only. No target access, no firmware installation.
set -euo pipefail
cd "$(dirname "$0")/../.."
repo=${STAGE_GIT:-$(git rev-parse --show-toplevel)}
src=$PWD/r116/native
out=$PWD/build/r116/linked
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop"
mkdir -p "$out"
git -C "$repo" archive 64061fdd9210dfe88fb06931cbe32bf4b68a3c8a:labs \
  apc-emulator/{performance,r66/files.hpp,r68,r101,r105,web/live,web/*.js} \
  patchbay/{include,src/engine.cpp} sequencer/{include,src} \
  usb-descriptors/{pico-drive,src,r80,r50} lua-runtime/vendor/lua-5.4.8.tar.gz |tar -C "$out" -xf -
cd "$out/apc-emulator"
git -C "$repo" show 8824ebaa0cff82977492cdd221e902de4811f230:labs/patchbay/r117/rack.hpp >r101/rack.hpp
for f in console.hpp mailbox.hpp r105.patch; do
  git -C "$repo" show "8a8442ca1966dc7cedb05a8a21ad9bc758585af6:labs/lua-runtime/r118/$f" >"r101/$f"
done
if [[ ${1:-} != prepare ]]; then
  bash r101/build.sh >../prepare.log 2>&1 || { tail -18 ../prepare.log; exit 1; }
fi
test ! -e "$stop"
patch --batch -s -p1 <r101/r105.patch
if [[ ${1:-} == prepare ]]; then exit 0; fi
test ! -e "$stop"
bash r105/build.sh fast >../baseline.log 2>&1 || { tail -18 ../baseline.log; exit 1; }
elf=build/r105/ram/apc_live.elf
cp "$elf" ../baseline.elf
test ! -e "$stop"
cp "$src/lamps.hpp" r101/
patch --batch -s -p1 <"$src/lamps.patch"
bash r105/build.sh fast >../return.log 2>&1 || { tail -18 ../return.log; exit 1; }
arm-none-eabi-size ../baseline.elf "$elf" | tee ../sizes.txt
arm-none-eabi-nm -C "$elf" >../symbols.txt
grep -F r116::lamps ../symbols.txt
grep -F r118:: ../symbols.txt | head -3
if grep -E 'r97::WeAct|tuh_midi| show_audio' ../symbols.txt; then exit 1; fi
for image in ../baseline.elf "$elf"; do
  arm-none-eabi-nm "$image" | grep -E ' __flash_binary_end| __bss_end| __HeapLimit'
done
