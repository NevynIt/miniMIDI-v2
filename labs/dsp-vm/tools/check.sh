#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
for mode in FLOAT32 FIXED16 FIXED32 FLOAT64; do
  dir=build-$mode
  cmake -S . -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DDSP_ARITHMETIC="${mode%??}" -DDSP_PRECISION="${mode: -2}" -DDSP_PHASE_BITS="${DSP_PHASE_BITS:-32}"
  cmake --build "$dir"
  ctest --test-dir "$dir" --output-on-failure
done
