#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
: "${PICO_TINYUSB_PATH:?Use the APC USB host TinyUSB checkout}"
: "${PICO_SDK_PATH:?Use the Pico SDK}"
dir="$(realpath -m "${1:?Pass a private output directory}")"
export SOURCE_DATE_EPOCH=1797811200
python3 pio.py "${R163_ARCHIVE:-/mnt/data/Crossing-1.5/R177/base/inputs/rp/dependencies.tar.gz}" "$dir"
cmake -S . -B "$dir" -G Ninja -DPICO_TINYUSB_PATH="$PICO_TINYUSB_PATH" -DPICO_PIO_USB_PATH="$dir/pio" -DCMAKE_BUILD_TYPE=Release
cmake --build "$dir" -j6
arm-none-eabi-size "$dir/mpk_host.elf"
test "$(stat -c %s "$dir/mpk_host.bin")" -le 131072
