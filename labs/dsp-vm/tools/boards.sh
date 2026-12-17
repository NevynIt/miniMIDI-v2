#!/usr/bin/env bash
# Build stock flash images or the RP2040 SRAM experiment. No hardware access.
set -euo pipefail
cd "$(dirname "$0")/.."
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
stage=build-harmony
name=dsp-vm
fixture=usb_harmony
tide=OFF
case "${1:-}" in
  "") targets=(pico pico2); ram=OFF ;;
  --ram) targets=(pico); ram=ON ;;
  --tide) targets=(pico pico2); ram=OFF; tide=ON; stage=build-tide; name=dsp-vm-tide; fixture=usb_tide ;;
  *) echo "Usage: $0 [--ram|--tide]" >&2; exit 2 ;;
esac
mkdir -p "$stage/build" artifacts
cmake -G Ninja -S . -B build-FIXED16 -DCMAKE_BUILD_TYPE=Release -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32
cmake --build build-FIXED16 --target cli --parallel 6
python3 pico/usb/demo.py "$@"
tide_flag=0
if [[ $tide == ON ]]; then tide_flag=1; fi
# Run the production USB adapter against simulated packets first.
c++ -std=c++20 -O2 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_NATIVE_CHAIN=1 \
  -Iinclude -Ibuild-FIXED16 -I"$stage/src" -I"$stage/build" -DDSP_TIDE="$tide_flag" \
  pico/usb/engine.cpp "tests/$fixture.cpp" build-FIXED16/libdsp.a -o "$stage/usb-test"
"$stage/usb-test"
for board in "${targets[@]}"; do
  out=$stage/$board
  if [[ $ram == ON ]]; then out+=-ram; fi
  cmake -G Ninja -S "$stage/firmware" -B "$out" -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD="$board" \
    -DMM_ENGINE="$PWD/pico/usb" -DMM_DSP_VM="$PWD" -DDSP_USB_RAM="$ram" -DDSP_TIDE="$tide"
  cmake --build "$out" --parallel 8
  arm-none-eabi-size "$out/mm_usb.elf"
  if [[ $ram == ON ]]; then
    picotool info -a "$out/mm_usb.uf2"
    continue
  fi
  chip=rp2040
  if [[ $board == pico2 ]]; then chip=rp2350; fi
  file=artifacts/$name-$board-$chip.uf2
  cp "$out/mm_usb.uf2" "$file"
  picotool info -a "$file"
done
