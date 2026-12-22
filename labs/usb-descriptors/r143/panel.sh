#!/usr/bin/env bash
# Build the R122 candidate in a separate tree. No flash or device operations.
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
stop=/tmp/minimidi-watch-20261219/STOP
guard() { test ! -e "$stop" && test ! -L "$stop" || exit 1; }
guard
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export SOURCE_DATE_EPOCH=1797811200
p="$PWD/build/r127"
b="$PWD/build/r143/panel"
link=1b4f3c53da26c36c6660c1f2c0f8d77346ac1d10
mkdir -p "$b/r120"
cp "$p"/{ids.hpp,expected.json,r9_weact.h,fixture} "$b/"
cp "$p/r120/"{adapter.hpp,wire.hpp,ring.hpp,control.hpp,r9.pio,drift.hpp} "$b/r120/"
git show "$link:labs/audio-buffers/r120/pico.hpp" > "$b/r120/pico.hpp"
for role in A C; do
    guard
    board=pico
    if [[ $role == A ]]; then board=r9_weact; fi
    dir="$b/$role"
    mkdir -p "$dir"
    cp "$p/$role/"{profile.h,descriptors.bin} "$dir/"
    log="$dir/build.log"
    cmake -S r127 -B "$dir" -G Ninja -DPICO_BOARD="$board" -DR127_ROOT="$b" -DR143_PANEL=ON \
      -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DPICO_TINYUSB_PATH="$p/tinyusb" >"$log" 2>&1 || { tail -20 "$log"; exit 1; }
    cmake --build "$dir" -j4 >>"$log" 2>&1 || { grep -E "error:|failed|overflowed|undefined reference" "$log" | tail -16; exit 1; }
    g++ -std=c++17 -DR143_PANEL -Wall -Wextra -Werror -O2 -DR127_CLIENT="'$role'" r127/client.cpp -lasound -o "$b/client-$role"
done
python3 -B r127/budget.py "$b"
