#!/usr/bin/env bash
# Compile and size only. No deployable outputs are installed.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
for board in pico pico2; do
    [[ ! -e $stop && ! -L $stop ]] || exit 97
    b=$PWD/build/r94/$board
    cmake -S r94 -B "$b" -G Ninja -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=MinSizeRel \
        -DPICO_NO_PICOTOOL=1 -DFETCHCONTENT_FULLY_DISCONNECTED=ON > "$b.config"
    cmake --build "$b" --target trio --parallel 3 > "$b.log" || { tail -30 "$b.log"; exit 1; }
    arm-none-eabi-size "$b/trio.elf"
done
