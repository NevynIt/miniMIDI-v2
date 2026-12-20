#!/bin/sh
# Run after make test-studio, which supplies the same generated programs and Fixed16 library.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/r19
"${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -ffp-contract=off -Ibuild/studio-host -Ibuild/studio -Ibuild -Isrc -Iengine/duet \
  -Istudio -Istudio/parts -Iensemble -Iensemble/dsp-vm/include -Iensemble/patchbay/include -Iensemble/sequencer/include \
  -Iensemble/sequencer/examples -DMM_ENSEMBLE=1 -DMM_DUET=1 -DMM_STUDIO=1 -DDSP_CORE_ONLY=1 \
  -DDSP_FIXED=1 -DDSP_NATIVE_CHAIN=1 -DDSP_PHASE_BITS=32 -DDSP_PRECISION=16 \
  r19/local.cpp studio/engine.cpp studio/band.cpp ensemble/patchbay/src/engine.cpp \
  ensemble/sequencer/src/*.cpp ensemble/sequencer/examples/grooves.cpp build/studio-host/libdsp.a -o build/r19/local
