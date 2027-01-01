#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
: "${PICO_TINYUSB_PATH:?Use the APC USB host TinyUSB checkout}"
: "${PICO_SDK_PATH:?Use the Pico SDK}"
dir="$(realpath -m "${1:?Pass a private output directory}")"
if [[ ${WS_PIZERO:-OFF} == ON ]]; then export WS_PIO_HOST=ON; fi
if [[ ${PICO_NO_FLASH:-OFF} == ON && ${WS_PIZERO:-OFF} != ON ]]; then
  echo 'The RAM check requires WS_PIZERO=ON' >&2
  exit 1
fi
export SOURCE_DATE_EPOCH=1797811200
python3 pio.py "${R163_ARCHIVE:-/mnt/data/Crossing-1.5/R177/base/inputs/rp/dependencies.tar.gz}" "$dir" "${WS_PIO_HOST:-OFF}"
if [[ ${WS_PIZERO:-OFF} == ON && ${PICO_NO_FLASH:-OFF} != ON && ${MM_NATIVE_ONLY:-OFF} != ON ]]; then
  bash card.sh "$dir/readonly"
fi
cmake -S . -B "$dir" -G Ninja -DMM_NATIVE_ONLY="${MM_NATIVE_ONLY:-OFF}" -DPICO_NO_FLASH="${PICO_NO_FLASH:-OFF}" -DWS_PIZERO="${WS_PIZERO:-OFF}" -DWS_PIO_HOST="${WS_PIO_HOST:-OFF}" -DPICO_TINYUSB_PATH="$PICO_TINYUSB_PATH" -DPICO_PIO_USB_PATH="$dir/pio" -DCMAKE_BUILD_TYPE=Release
cmake --build "$dir" -j6
arm-none-eabi-size "$dir/mpk_host.elf"
test "$(stat -c %s "$dir/mpk_host.bin")" -le 131072
# Keep 8 KiB for the SDK heap, queues and USB allocations below the core 0 stack.
symbols=$(arm-none-eabi-nm "$dir/mpk_host.elf")
end=$(awk '$3=="__end__" {print $1}' <<<"$symbols")
stack=$(awk '$3=="__StackBottom" {print $1}' <<<"$symbols")
test "$((16#$stack - 16#$end))" -ge 8192
