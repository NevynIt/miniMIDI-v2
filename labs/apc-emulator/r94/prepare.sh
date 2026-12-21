#!/usr/bin/env bash
# No network, hardware or writes to other worktrees.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
running() { [[ ! -e $stop && ! -L $stop ]] || exit 97; }
running
out=$PWD/build/r94
mkdir -p "$out" web/r94
git -C ../.. archive 98ac4ffc01fe5fe51cb4b1108e8b57b4f4391ea6 \
  labs/mmedia/{LICENSE,package.json,r90,r46,src} labs/dsp-vm/studio/ember.dsp | tar xm -C "$out"
git -C ../.. archive 3009c3e39ec65a422b679d4df4ae38d90ef18461 \
  labs/lua-runtime/{r86/results/midi.csv,vendor/lua-5.4.8.tar.gz} | tar xm -C "$out"
m=$out/labs/mmedia
if [[ ! -d $out/REED ]]; then
    node "$m/r90/pack.mjs" minimal "$out/REED"
fi
node "$m/r90/pack.mjs" verify "$out/REED"
running
tar xmf "$out/labs/lua-runtime/vendor/lua-5.4.8.tar.gz" -C "$out"
make -s -j2 -C "$out/lua-5.4.8/src" lua
"$out/lua-5.4.8/src/lua" r94/bind.lua "$out/REED/setup.lua"
d=../dsp-vm
cmake -S "$d" -B "$out/dsp" -G Ninja -DCMAKE_BUILD_TYPE=Release -DDSP_CORE_ONLY=ON \
  -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 > "$out/config.txt"
cmake --build "$out/dsp" --target dsp --parallel 3
running
c++ -std=c++20 -O2 -I"$d/include" -I"$out/dsp" -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 \
    -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1 "$d/sampler/freeze.cpp" "$out/dsp/libdsp.a" -o "$out/freeze"
"$out/freeze" < "$out/REED/EMBER.DSP" > "$out/ember.inc"
python3 -B r94/assets.py
running
{
    echo "miniMIDI · APC Emulator · R94"
    cat ../../LICENSE
    echo
    echo "APC component adapted from NevynIt's GridPico web/apc (2fa0706)"
    cat GRIDPICO-LICENSE
    echo
    echo "Reed sample and control package from mMedia R90 (98ac4ffc01fe)"
    cat "$m/LICENSE"
    echo
    cat "$d/NOTICE.md"
} > web/r94/licenses.txt
