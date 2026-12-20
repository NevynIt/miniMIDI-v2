#!/usr/bin/env bash
# Completely offline. Never flash or enumerate a device.
set -euo pipefail
cd "$(dirname "$0")/.."
export SOURCE_DATE_EPOCH=1797724800
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
bash r17/modules.sh
b=build-r17
source r17/flags.sh
c++ "${flags[@]}" -O3 -Wall -Wextra -Werror r17/host.cpp r17/twins.cpp -o "$b/host"
cmake -S r17 -B "$b" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
  -DFETCHCONTENT_FULLY_DISCONNECTED=ON
cmake --build "$b" -j4
arm-none-eabi-size "$b/trial.elf"
sha256sum "$b/trial.uf2"
