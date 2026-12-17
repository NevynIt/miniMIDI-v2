#!/usr/bin/env bash
# Compile-only. Use after check.sh with the same phase width.
set -eu
cd "$(dirname "$0")/.."
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
for board in pico pico2; do
  mode=FIXED16
  if [[ $board == pico2 ]]; then mode=FLOAT32; fi
  dir=build-$board
  mkdir -p "$dir"
  build-$mode/cli assemble examples/pluck.dsp "$dir/pluck.dvm"
  python3 -c 'import sys; print(",".join(map(str,open(sys.argv[1],"rb").read())))' "$dir/pluck.dvm" > "$dir/program.inc"
  cmake -S pico -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD="$board" -DDSP_ARITHMETIC="${mode%??}" -DDSP_PRECISION="${mode: -2}" -DDSP_PHASE_BITS="${DSP_PHASE_BITS:-32}"
  build-$mode/cli pack examples/ensemble.rack "$dir/ensemble.dvr"
  python3 -c 'import sys; print(",".join(map(str,open(sys.argv[1],"rb").read())))' "$dir/ensemble.dvr" > "$dir/rack.inc"
  cmake --build "$dir" --target probe rack_probe
  arm-none-eabi-size "$dir/rack_probe.elf"
  arm-none-eabi-size "$dir/probe.elf"
done
