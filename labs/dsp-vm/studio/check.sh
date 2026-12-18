#!/usr/bin/env bash
# Pass the absolute path to the USB descriptors lab, not its repository root.
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")/.."
usb=${1:-/workspace/labs/usb-descriptors/labs/usb-descriptors}
snapshot="$usb/ensemble/dsp-vm"
mkdir -p build-studio
cd build-studio
printf '#define MM_CHANNELS 2\n#define MM_MIDI_PORTS 2\n' >profile.h
cp "$usb/build/ensemble/HARMONY.DSP" .
cmake -S "$snapshot" -B native -G Ninja -DCMAKE_BUILD_TYPE=Release -DDSP_CORE_ONLY=ON \
  -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32
cmake --build native --target dsp --parallel 5
c++ -std=c++20 -O2 -Wall -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 \
  -DDSP_NATIVE_CHAIN=1 -DDSP_CORE_ONLY=1 -I. -Inative -I"$snapshot/include" -I"$usb/src" \
  ../studio/check.cpp native/libdsp.a -o check
./check
if [[ ${2:-} == --page ]]; then
    "${PYTHON:-python3}" ../studio/check_page.py "$usb"
    cp "$usb/build/ensemble/BAND.TXT" .
    c++ -std=c++20 -O2 -Wall -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 \
      -DDSP_NATIVE_CHAIN=1 -DDSP_CORE_ONLY=1 -I. -Inative -I"$snapshot/include" -I"$usb/src" \
      -I"$usb/studio" -I"$usb/ensemble" ../studio/check_loader.cpp native/libdsp.a -o check_loader
    ./check_loader
fi
