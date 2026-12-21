#!/bin/bash
# Host checks, pinned inputs and offline build only.
set -euo pipefail
cd "$(dirname "$0")/.."
b="$PWD/build/r42"
mkdir -p "$b"/{up,logs,gen}
git -C ../.. archive 01861f2a89bcfa8a5def8dc0d206ff3c46cfe81c labs/stack-boot/{r40,r41} | tar -xf - --strip-components=2 -C "$b/up"
git -C ../.. archive a917680e32aac1e98450629c91ab793351f4d4b5 labs/stack-boot/r73 | tar -xf - --strip-components=2 -C "$b/up"
g++ -std=c++17 -Wall -Wextra -Werror r42/check_wire.cpp -o "$b/check"
"$b/check"
(cd "$b/up/r40" && python3 -B pack.py)
python3 -B r42/prepare.py
g++ -std=c++17 -O2 -I"$b/gen" "$b/up/r41/full/bank.cpp" -o "$b/bank"
"$b/bank" > "$b/bank.bin" 2>"$b/expected.h"
cmp "$b/bank.bin" <(tail -c +16385 "$b/up/r41/full/results/candidate.bin")
cmake -G Ninja -S r42 -B "$b/pico" -DPICO_BOARD=pico -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build "$b/pico" --target resident -j6
arm-none-eabi-size "$b/pico/resident.elf"
python3 -B r42/prepare.py pack
