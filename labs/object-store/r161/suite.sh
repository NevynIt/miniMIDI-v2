#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
here=$PWD
d=$1
mode=${2:-asan}
mkdir -p "$d/$mode"
out=$d/$mode
l=$d/labs
flags=(-std=c++17 -DR134_SMALL -DR14 -DR12_PAGES=8 -Wall -Wextra -Werror -I"$l/dsp-vm" -I"$l/mmedia/r134" -I"$l/object-store/r138" -I"$d/fat" -I"$here/runtime")
opt=(-O2)
if [[ $mode == asan ]]; then opt=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie -no-pie);fi
for f in ff ffunicode; do gcc -std=c11 "${opt[@]}" -c "$d/fat/$f.c" -o "$out/$f.o";done
c++ "${flags[@]}" "${opt[@]}" full.cpp "$l/object-store/r138/disk.cpp" "$out/ff.o" "$out/ffunicode.o" -o "$out/full"
c++ "${flags[@]}" "${opt[@]}" faults.cpp -o "$out/faults"
c++ "${flags[@]}" "${opt[@]}" pack.cpp -o "$out/pack"
c++ "${flags[@]}" "${opt[@]}" "$l/mmedia/r142/selected.cpp" -o "$out/prepare"
c++ "${flags[@]}" "${opt[@]}" tide.cpp -o "$out/tide"
cd "$out"
run=$(mktemp -d "$out/check.XXXXXX")
cd "$run"
cp "$here"/fixtures/Night.mmp .
cp "$here/signals.mjs" "$d/" 2>/dev/null || cmp "$here/signals.mjs" "$d/signals.mjs"
node "$d/signals.mjs"
"$out/prepare" Prepare raw/Light.sf2 2 viaSF 12 24 1 1 200000
"$out/prepare" Prepare raw/Dusk.dspreset 0 viaDS 12 24 1 1 200000
diff -r viaSF viaDS
cmp viaSF/Waves/Level01.wav "$here/fixtures/Dusk.wav"
cmp raw/Waves/Wood.wav "$here/fixtures/Wood.wav"
"$out/tide"
"$out/prepare" Prepare Tide.dspreset 0 Bank 12 0 0 0 1500000
parts=(TIDE.WAV TIDE.WAV Tide.dspreset Tide.dspreset Stereo/Prepared.dspreset Bank/Prepared.dspreset Stereo/Waves/Level01.wav Bank/Waves/Level01.wav)
for f in Light.sf2 Wood.dspreset Dusk.dspreset Waves/{Wood,Dusk}.wav; do parts+=("$f" "raw/$f"); done
for f in Prepared.dspreset Waves/Level0{1,2,3}.wav;do parts+=("Ready/$f" "viaSF/$f");done
"$out/pack" Full.mmp "${parts[@]}" LICENSE.txt "$here/fixtures/LICENSE.txt"
"$out/full"
"$out/faults"
sha256sum Night.mmp Full.mmp USB.mmp SD.mmp
cp Full.mmp USB.mmp "$out/"
