#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
profile=${1:-r39}
stream=OFF
dense=OFF
aligned=OFF
case "$profile" in
    r39) grouped=OFF ;;
    r81) grouped=ON ;;
    r81/stream) grouped=ON; stream=ON ;;
    r81/dense) grouped=ON; stream=ON; dense=ON ;;
    r81/aligned) grouped=ON; stream=ON; dense=ON; aligned=ON ;;
    *) exit 2 ;;
esac
out="$PWD/build/$profile"
mkdir -p "$out/logs"
for board in pico pico2; do
    d="$out/$board"
    cmake -S r39 -B "$d" -G Ninja -DALIGNED_PCM="$aligned" -DDENSE_PCM="$dense" -DSTREAM_PCM="$stream" -DGROUPED_PCM="$grouped" -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release >"$d.log" 2>&1 || { tail -16 "$d.log";exit 1; }
    cmake --build "$d" -j6 >>"$d.log" 2>&1 || { grep -C1 'error:' "$d.log" | cut -c1-200 | head -38; tail -6 "$d.log" | cut -c1-200;exit 1; }
    arm-none-eabi-size "$d/turn.elf"
    sha256sum "$d/turn.bin"
done
