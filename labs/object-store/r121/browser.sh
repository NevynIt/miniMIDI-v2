#!/bin/bash
# Linux, FatFs from build.sh, Chromium and the pinned R115 checks. Files only.
set -euo pipefail
cd "$(dirname "$0")"
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e $stop && ! -L $stop ]]
a=$(realpath "$1")
d=$(realpath "$2")
zip=$(realpath "$3")
cc -O2 -I"$a" extract.c "$a"/{ff.c,ffunicode.c} -o "$d/read"
mkdir "$d/flash" "$d/miniMIDI"
mkdir "$d/miniMIDI/R115-01"
(cd "$d/flash"; ../read ../MMLAUNCH.img '' START.HTM RECOVER.TXT VERSION.TXT)
(cd "$d/miniMIDI/R115-01"
 ../../read ../../SIMSTUDIO.img miniMIDI/R115-01/ START.HTM MMEDIA.HTM APC.HTM ALPHA.HTM BANK.BIN LOCAL.TXT LICENSE.TXT CREDITS.TXT SHA256.TXT PACK.JSON
 cmp SHA256.TXT "$a/labs/mmedia/r115/results/SHA256.TXT"
 sha256sum --check SHA256.TXT)
cp "$zip" "$d/R115.zip"
git -C ../../.. archive 3f43acb258aa labs/mmedia/{package.json,r98,r115} |tar xC "$d"
cd "$d/labs/mmedia"
mkdir node_modules
ln -s "$(npm root -g)/playwright" node_modules/playwright
ln -s /workspace/labs/mmedia/labs/mmedia/node_modules/fflate node_modules/fflate
l="$a/labs"
g++ -std=c++20 -O2 -I"$l/apc-emulator" -I"$l/apc-emulator/build/r101" -I"$l/patchbay/include" -I"$l/sequencer/include" \
 -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti \
 r115/alpha.cpp "$l"/patchbay/src/engine.cpp "$l"/sequencer/src/{editor,player,transport,record}.cpp -o "$d/native"
# Disconnect every AudioDestinationNode. Keep the analyser. Exercise file: only.
sed -e '/window.master = this;/a\      return destination;' \
 -e '/^  await loopback(patch);/,/^  );/d' \
 -e '/const saved = readFileSync/a\  report.edit = JSON.parse(saved);' \
 -e 's@const moved = join(work, .*@const moved = join(delivery, root);@; /mkdirSync(moved);/d; /writeFileSync(join(moved, n), b);/d' \
 r115/check.mjs > r115/fromdisk.mjs
[[ ! -e $stop && ! -L $stop ]]
if [[ ${SHORT_PLAY:-0} == 1 ]]; then
  sed -i '/^  await rehearsal();/,+1d' r115/fromdisk.mjs
fi
node r115/fromdisk.mjs "$d" "$d"
