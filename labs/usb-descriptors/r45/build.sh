#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop" && test ! -L "$stop" || exit 1
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
src=${TINYUSB_REPO:-/workspace/labs/probe-hub/labs/probe-hub/build/tinyusb-next}
build=build/r45
mkdir -p "$build/tinyusb"
git -C "$src" archive dae3f9a366bfcddbf9dcf1b48d7500286a849539 | tar -xf - -C "$build/tinyusb"
cmake -G Ninja -B "$build/fw" -S r45 -DCMAKE_BUILD_TYPE=Release -DPICO_TINYUSB_PATH="$PWD/$build/tinyusb" -DPICO_BOARD=pico
cmake --build "$build/fw" -j6
arm-none-eabi-size "$build/fw/hub_program.elf"
sha256sum "$build/fw/hub_program.bin"
