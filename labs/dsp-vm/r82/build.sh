#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
running() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
running
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
git diff --exit-code 178443a1155736b2960c260080ef30865a5a277e -- r64/{starter.hpp,reference.hpp,prepare.py,results} examples/duo.rack
bash r64/prepare.sh
python3 r82/prepare.py
running
b=build-r82/pico
cmake -G Ninja -S r82 -B "$b" -DPICO_BOARD=pico -DCMAKE_BUILD_TYPE=Release -DPICO_NO_PICOTOOL=1 -DFETCHCONTENT_FULLY_DISCONNECTED=ON
cmake --build "$b" --parallel 4
arm-none-eabi-size "$b/keys.elf"
arm-none-eabi-nm -nS "$b/keys.elf" > "$b/keys.nm"
sha256sum "$b/keys.bin"
