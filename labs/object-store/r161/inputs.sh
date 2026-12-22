#!/bin/bash
# Pin the shared code, including the original redistributable examples.
set -euo pipefail
cd "$(dirname "$0")"
d=$1
mkdir -p "$d"
git -C ../../.. archive 2135009f55b1ae708fd3b76b2b631fc13e95f750 LICENSE \
  labs/mmedia/{LICENSE,package.json,src/samples.js} \
  labs/mmedia/r134/{originals.js,adapter.hpp,audio.hpp,decent.hpp,fatfs.hpp,reader.hpp,soundfont.hpp} \
  labs/mmedia/r142/{host.hpp,instrument.hpp,loop.hpp,prepare.hpp,selected.cpp,taps.hpp} \
  labs/dsp-vm/sampler/{player,crc}.hpp \
  labs/object-store/r138/{client.hpp,disk.cpp,fixture.hpp,model.hpp,shield.hpp,storage.hpp} |tar xC "$d"
git -C ../../.. archive e3cd03835a3d5daca817a57dbe626b63e553c542 labs/patchbay/r158/{maps,graph,project}.hpp |tar xC "$d"
git -C ../../.. archive 3f6a8b28eff023de9bc316c17d8c8e60891afab9 labs/sequencer/r160/tape.hpp |tar xC "$d"
root=/mnt/data/miniMIDI-parity
mkdir -p "$d/sections"
cp "$root"/R160/reference/sections/{song.bin,tape.bin,take1.r15,take2.r15} "$d/sections/"
cp "$root"/R159/factory/{Tines,Kit,Cascade}.m159 "$d/sections/"
(cd "$d/sections"; sha256sum --quiet -c - <<'EXPECTED'
ff7765279bea363512f9b0e591d957197eb923892c3412da78a3e3580b7c3df1  song.bin
9bdc7556f02f364f9d08507e019f5e361c6fc57f3aa13712d3b7cb78b601a2fb  take1.r15
332c9dfc1b88c59e3bfc502c298ba1b9ea9942c3117b9601c17b08a0394da7c9  take2.r15
3a8681ad06396a33063fad4035effb5e7ad0e04095cf4ebd3643d476af0cef4b  tape.bin
f9264b75cd926cfae47135a9f6f5871e0655c3fb0e0b5fcafd269333df4d6d29  Tines.m159
0d6c8f5fe562758a932d1a703764f9cf17aa12594e08b060e5551bea3e3886d7  Kit.m159
dd4fb12c225a8a6f2cf0490e9096608d07fd66e9f0f98bbdda89244357ac80a5  Cascade.m159
EXPECTED
)
