#!/bin/bash
# Only local, immutable lab inputs. No update, mount, or device client.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
check_stop() { test ! -e "$stop" && test ! -L "$stop" || exit 1; }
check_stop
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
b=build/r84
lua=$b/lua
mkdir -p "$lua/build-r69/score" "$b/trace/build/r08"
git -C ../.. archive 0bf8326e4251bcd9c1200448d95d15fdec78db6d:labs/lua-runtime engine.cmake examples include src vendor pico r69 tools/embed.py | tar x -C "$lua"
git -C ../.. archive 3027d79abf0322d52e730e8f8c423a10e26e7323:labs/sequencer include src r47/fixtures/settings.jsonl | tar x -C "$lua/build-r69/score"
git show 7ce0ac1a04eec6af647d3fa963d965cea8645b68:labs/dsp-vm/r64/starter.hpp > "$b/starter.hpp"
cmake -G Ninja -S studio/sim -B build/r08 -DCMAKE_BUILD_TYPE=Release
cmake --build build/r08 -j6
cp build/r08/dsp-core/sine.inc "$b/"
(cd "$b/trace" && printf 'trace\nshow 1\nrun 12288\nendtrace\n' | ../../../build/r08/pico)
check_stop
python3 r84/prepare.py
g++ -std=c++20 -O2 -Wall -Wextra -Werror -I"$b" -Iensemble/dsp-vm/include r84/reference.cpp -o "$b/reference"
"$b/reference" > "$b/glass.s16"
cmake -G Ninja -S "$lua/pico" -B "$b/fw" -DPICO_BOARD=pico -DMM_R69=ON -DMM_WIRED_UART=ON \
    -DMM_CDC_ONLY=ON -DMM_YD_FREE_GP20_21=OFF -DCMAKE_BUILD_TYPE=Release -DR84="$PWD/r84"
cmake --build "$b/fw" -j6
check_stop
arm-none-eabi-size "$b/fw/lua_probe.elf"
sha256sum "$b/fw/lua_probe.uf2" "$b/glass.s16"
