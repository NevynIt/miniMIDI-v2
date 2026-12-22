#!/bin/bash
set -euo pipefail
ulimit -c 0
src=$(cd "$(dirname "$0")" && pwd)
out=${OUT:-"$src/build"}
z=${ZERO_WORK:-/mnt/data/zero-work}
inputs=${INPUTS:-"$src/inputs"}
if [[ ! -d "$inputs" ]]; then inputs=/mnt/data/miniMIDI-parity; fi
export PATH="$z/cross/usr/bin:$PATH"
export LD_LIBRARY_PATH="$z/cross/usr/lib/x86_64-linux-gnu"
for arch in arm aarch64;do
    if [[ $arch == arm ]];then
        target=arm-linux-gnueabihf
        flags=(-B"$z/crt/" -march=armv6 -marm -mfpu=vfp -mfloat-abi=hard)
        qemu=(qemu-arm -cpu arm1176 -L "$z/pi")
    else
        target=aarch64-linux-gnu
        flags=(-mcpu=cortex-a53)
        qemu=(qemu-aarch64 -cpu cortex-a53 -L "$z/cross/usr/aarch64-linux-gnu")
    fi
    mkdir -p "$out/$arch"
    cd "$out/$arch"
    cc=("$target-g++-12" --sysroot="$z/cross" "${flags[@]}" -Os -fno-exceptions -fno-rtti)
    "${cc[@]}" -std=c++17 -c "$src/adapter.cpp" -o adapter.o
    "$target-ar" rcs libhat162.a adapter.o
    "$target-size" adapter.o
    "${cc[@]}" -std=c++20 -c "$inputs/R159/runtime/engine.cpp" -o engine.o
    "${cc[@]}" -std=c++17 -I"$inputs/R158" -I"$inputs/R159/runtime" "$src/replay.cpp" adapter.o engine.o -o replay
    "${qemu[@]}" ./replay > replay.txt
    tail -2 replay.txt
    "${cc[@]}" -std=c++17 -DHAT_MOCK_CALLS -I"$src/test" "$src/drivers.cpp" -Wl,--wrap={open,close,ioctl,write,flock} -o drivers
    if "$target-nm" -u drivers | grep -E ' (open|open64|ioctl|write|flock)@'; then exit 1; fi
    "${qemu[@]}" ./drivers > drivers.txt
    diff ../drivers.txt drivers.txt
    "${cc[@]}" -std=c++17 -I"$inputs/R160/runtime" "$src/clock_test.cpp" "$inputs"/R160/runtime/src/*.cpp -o clock
    "${qemu[@]}" ./clock > clock.txt
    diff ../clock.txt clock.txt

    for f in *.rgb; do cmp "$f" "../$f"; done
    diff <(sed '/^Surface=/d' ../replay.txt) <(sed '/^Surface=/d' replay.txt)
done
