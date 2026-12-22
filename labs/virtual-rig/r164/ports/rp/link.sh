#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/../.."
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
for board in pico pico2;do
 b=build/sdk-$board
 mkdir -p "$b"
 python3 -c 'print(",".join(map(str,open("reference/Crossing.mmp","rb").read())))' >"$b/project.inc"
 cmake -G Ninja -S ports/rp -B "$b" -DPICO_BOARD="$board" -DPICO_NO_PICOTOOL=1 \
 -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DCMAKE_BUILD_TYPE=MinSizeRel >"$b/config.log" 2>&1
 cmake --build "$b" -j4 > "$b/link.log" 2>&1
 arm-none-eabi-size "$b/link_test.elf"
 grep -E "FLASH:|RAM:" "$b/link.log"
 arm-none-eabi-nm "$b/link_test.elf" | grep -E " (__StackBottom|__StackTop|__end__)$"
done
