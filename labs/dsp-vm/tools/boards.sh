#!/usr/bin/env bash
# Build stock flash images or the RP2040 SRAM experiment. No hardware access.
set -euo pipefail
cd "$(dirname "$0")/.."
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
case "${1:-}" in
  "") targets=(pico pico2); ram=OFF ;;
  --ram) targets=(pico); ram=ON ;;
  *) echo "Usage: $0 [--ram]" >&2; exit 2 ;;
esac
mkdir -p build-harmony/build artifacts
cmake -G Ninja -S . -B build-FIXED16 -DCMAKE_BUILD_TYPE=Release -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32
cmake --build build-FIXED16 --target cli --parallel 6
build-FIXED16/cli pack examples/harmony.rack build-harmony/build/harmony.dvr
python3 pico/usb/demo.py
# Run the production USB adapter against simulated packets first.
c++ -std=c++20 -O2 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1 \
  -Iinclude -Ibuild-FIXED16 -Ibuild-harmony/src -Ibuild-harmony/build \
  pico/usb/engine.cpp tests/usb_harmony.cpp build-FIXED16/libdsp.a -o build-harmony/usb-test
build-harmony/usb-test
for board in "${targets[@]}"; do
  out=build-harmony/$board
  if [[ $ram == ON ]]; then out+=-ram; fi
  cmake -G Ninja -S build-harmony/firmware -B "$out" -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD="$board" \
    -DMM_ENGINE="$PWD/pico/usb" -DMM_DSP_VM="$PWD" -DDSP_USB_RAM="$ram"
  cmake --build "$out" --parallel 8
  arm-none-eabi-size "$out/mm_usb.elf"
  if [[ $ram == ON ]]; then
    picotool info -a "$out/mm_usb.uf2"
    continue
  fi
  chip=rp2040
  if [[ $board == pico2 ]]; then chip=rp2350; fi
  file=artifacts/dsp-vm-$board-$chip.uf2
  cp "$out/mm_usb.uf2" "$file"
  picotool info -a "$file"
done
