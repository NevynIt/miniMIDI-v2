#!/usr/bin/env bash
# Offline only. No device discovery, deployment or sound.
set -euo pipefail
cd "$(dirname "$0")/.."
b=build/r85
mkdir -p "$b" web/r85
cxx=(-std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
g++ "${cxx[@]}" -g -O1 -no-pie -fsanitize=address,undefined r85/main.cpp -o "$b/native"
if [[ ${1:-} == native ]]; then exit; fi
make web/r85/trial.js
src=${TINYUSB_REPO:-/workspace/labs/probe-hub/labs/probe-hub/build/tinyusb-next}
mkdir -p "$b/tinyusb"
git -C "$src" archive dae3f9a366bfcddbf9dcf1b48d7500286a849539 | tar -x -C "$b/tinyusb"
for target in pico pico2; do
  cmake -S hardware -B "$b/$target" -G Ninja -DPICO_TINYUSB_PATH="$PWD/$b/tinyusb" -DAPC_R85=ON -DPICO_BOARD="$target" \
      -DCMAKE_BUILD_TYPE=Release > "$b/$target-cmake.txt"
  cmake --build "$b/$target" --target hub_program --parallel 3 > "$b/$target-build.txt" || {
    tail -40 "$b/$target-build.txt"; exit 1;
  }
  arm-none-eabi-size "$b/$target/hub_program.elf"
  sha256sum "$b/$target/hub_program.bin"
done
