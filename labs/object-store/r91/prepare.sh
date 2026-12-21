#!/bin/bash
# Export completed lab inputs from local Git objects. No sibling build directories.
set -euo pipefail
umask 077
cd "$(dirname "$0")"
here=$PWD
out=$(realpath "$1")
test -e "$out/r65/night.img" || bash ../r65/build.sh "$out"
mkdir "$out/r91"
d="$out/r91"
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
extract() { git -C ../../.. archive "$@" | tar xm -C "$d"; }
extract cc62abd4e3570e697a7b863bfad7236e15c632cf \
    labs/dsp-vm/{r64,r76,r18/studio.sha256,sampler,studio,examples/duo.rack} \
    labs/usb-descriptors/{studio,ensemble,src}
extract 3027d79abf0322d52e730e8f8c423a10e26e7323 labs/sequencer/{include,src,r04/project.hpp,studio}
seq="$d/labs/sequencer"
g++ -std=c++20 -O2 -I"$seq" -I"$seq/include" morning.cpp \
    "$seq"/src/{transport,player,record,editor}.cpp -o "$d/compose"
"$d/compose" > "$d/morning.sqc"
python3 fixtures.py "$out"
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
cd "$d/labs/dsp-vm"
patch -s r76/deck.hpp < "$here/paged.patch"
bash r64/prepare.sh
source r64/flags.sh
g++ "${flags[@]}" -O2 sampler/freeze.cpp "$b/packer/libdsp.a" -o "$d/freeze"
"$d/freeze" <studio/ember.dsp >"$d/ember.inc"
