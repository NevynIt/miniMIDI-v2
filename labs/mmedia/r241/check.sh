#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
w=${WORK:?set WORK to an absolute scratch directory}
mkdir -p "$w"
if [[ -d inputs ]]; then
 cp -r inputs/. "$w/"
else
 f=${FIRMWARE:-/mnt/data/Firmware}
 pins=$PWD/pins.txt
 (cd "$f"; sha256sum -c "$pins"; for i in 204 207 208 230; do (cd R$i; sha256sum --quiet -c SHA256SUMS); done)
 cp "$f"/{R204/include/fw.h,R207/memory.h,R208/numeric208.h,R230/pcm.h,R230/pcm.c,R230/ratio.c} "$w/"
 git -C ../../.. archive 7abeff13487f99edf4a90ba75ce760a6afa2f92e:labs/dsp-vm sampler/{player,crc}.hpp |tar xf - -C "$w"
 cp ../r134/{adapter,reader,decent,soundfont}.hpp "$w/"
 node fixtures.mjs "$w"
fi
flags=(-I"$w" -Wall -Wextra -Werror -O2 -g -fsanitize=undefined,address -fno-sanitize-recover=all)
for i in pcm ratio;do gcc -std=c11 "${flags[@]}" -c "$w/$i.c" -o "$w/$i.o";done
defs=(-std=c++17 -DR134_SMALL -DR14 -DR12_PAGES=8 -fno-exceptions -fno-rtti)
g++ "${defs[@]}" "${flags[@]}" -no-pie media.cpp test.cpp "$w/pcm.o" "$w/ratio.o" -o "$w/test"
(cd "$w"; ./test > trace.csv)
g++ "${defs[@]}" -I"$w" -Os -fstack-usage -c media.cpp -o "$w/media.o"
size "$w/media.o"
sha256sum "$w"/{trace.csv,*.mmi,*.mid,*.wav}
if [[ -f golden.txt ]]; then (cd "$w";sha256sum -c "$OLDPWD/golden.txt");fi
