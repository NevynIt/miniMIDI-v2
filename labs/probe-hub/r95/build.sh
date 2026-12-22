#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export SOURCE_DATE_EPOCH=1797811200
for pin in tinyusb-next:dae3f9a366bfcddbf9dcf1b48d7500286a849539 Pico-PIO-USB:b186e36bea0f3bcc2ee94ca1fa81e7f71281443a; do
    tree=build/${pin%:*}
    [[ -d "$tree" && $(git -C "$tree" rev-parse HEAD) == "${pin#*:}" ]] || {
        echo "Expected $pin in $tree" >&2
        exit 1
    }
done
mkdir -p build/r95
c++ -std=c++17 -Wall -Wextra -Werror -O2 r95/test.cpp -o build/r95/test
build/r95/test
out=build/r95/alpha
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
cmake -S r95 -B "$out" -G Ninja -DCMAKE_BUILD_TYPE=Release -DPICO_TINYUSB_PATH="$PWD/build/tinyusb-next" -DPICO_PIO_USB_PATH="$PWD/build/Pico-PIO-USB"
cmake --build "$out" -j6
arm-none-eabi-size "$out"/r95.elf
sha256sum "$out"/r95.uf2
cmake -S r95/observer -B build/r95/observer -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/r95/observer -j6
sha256sum build/r95/observer/{observe,delta}.uf2
./bringup/delta check build/r95/observer/delta.uf2
