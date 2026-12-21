#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
for s in /tmp/minimidi*/STOP;do test ! -e "$s" && test ! -L "$s" || exit 125;done
w="$PWD/build/r67"; d="$w/build/r38"
if [[ ! -s "$d/fixture.inc" ]];then bash r67/upstream.sh;fi
python3 -B r67/windows.py
g++ -std=c++20 -Wall -Wextra -Werror -I"$w/up" -I"$w" -I"$d" -I"$d/upstream/src" -I"$d/upstream/r37" r67/check.cpp -o "$w/check"
"$w/check"
if [[ ${1:-} == sim ]]; then exit; fi
for board in pico pico2; do
    dest="$w/$board"
    cmake -G Ninja -B "$dest" -S r67 -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release > "$dest.log" 2>&1 || { tail -30 "$dest.log"; exit 1; }
    cmake --build "$dest" -j4 >> "$dest.log" 2>&1 || { tail -32 "$dest.log"; exit 1; }
    arm-none-eabi-size "$dest/release.elf"
    sha256sum "$dest/release.bin"
done
