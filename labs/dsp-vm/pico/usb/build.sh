#!/bin/sh
# Run from a USB lab kit root. All outputs live under its build directory.
set -eu
vm=$(cd "$(dirname "$0")/../.." && pwd)
rack=${1:-"$vm/examples/prism.rack"}
board=${2:-pico}
case "$board" in pico|pico2) ;; *) echo "Use pico or pico2" >&2; exit 2 ;; esac
test -f firmware/device.cpp && test -f src/engine.hpp || { echo "Run inside the USB descriptor kit" >&2; exit 1; }
make native
make rack-package DSP_VM="$vm" RACK="$rack"
python3 host/export.py "${PROFILE:-artifacts/six.json}"
out=build/vm-$board
cmake -G Ninja -S firmware -B "$out" -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD="$board" \
  -DMM_ENGINE="$vm/pico/usb" -DMM_DSP_VM="$vm" -DDSP_USB_RAM=ON \
  -DDSP_NATIVE_CHAIN="${DSP_NATIVE_CHAIN:-ON}" -DDSP_FM_WEIGHT_BITS="${DSP_FM_WEIGHT_BITS:-15}" \
  -DDSP_FM_ROUND="${DSP_FM_ROUND:-ON}"
cmake --build "$out" --parallel 6
cp build/rack.dvr "$out/patch.dvr"
arm-none-eabi-size "$out/mm_usb.elf"
echo "RAM image in $out/mm_usb.uf2"
