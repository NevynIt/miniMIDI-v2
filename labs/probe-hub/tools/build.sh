#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
profile=${1:-hub}
board=waveshare_rp2040_zero
name=probe-hub-zero-$profile
case $profile in
    demo) board=${2:-pico}; [[ "$board" == pico || "$board" == pico2 ]]; name=probe-hub-$board;;
    target|yd|panel) board=pico; name=probe-hub-$profile;;
    hub|sides|bench|four|rescue|diagnostic|pio1|led|run) ;;
    *) echo "Unknown profile $profile" >&2; exit 2;;
esac
sdk=${PICO_SDK_PATH:?set PICO_SDK_PATH}
dep=${DEBUGPROBE_PATH:-/reference/debugprobe}
test "$(git -c safe.directory='*' -C "$sdk" rev-parse HEAD)" = bddd20f928ce76142793bef434d4f75f4af6e433
test "$(git -c safe.directory='*' -C "$sdk/lib/tinyusb" rev-parse HEAD)" = 86ad6e56c1700e85f1c5678607a762cfe3aa2f47
test "$(git -C "$dep" rev-parse HEAD)" = 39e3c8d15ba36cd607a276d7dfe23bde03e88be0
dir=build/$name
rev=${HUB_REV:-$(git rev-parse --short=12 HEAD)}
export SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-$(git show -s --format=%ct "$rev")}
cmake -G Ninja -B "$dir" -S . -DPICO_BOARD="$board" -DPROFILE="$profile" -DHUB_REV="$rev" -DDEBUGPROBE_PATH="$dep" -DCMAKE_BUILD_TYPE=Release
cmake --build "$dir" -j8
arm-none-eabi-size "$dir"/hub_program.elf
mkdir -p artifacts/zero
if [ "$board" = waveshare_rp2040_zero ]; then
    for ext in elf uf2; do install -m 644 "$dir/hub_program.$ext" "artifacts/zero/$name.$ext"; done
    sha256sum "artifacts/zero/$name.uf2" | cut -d" " -f1 > "artifacts/zero/$name.uf2.sha256"
else
    cp "$dir/hub_program.uf2" "artifacts/$name.uf2"
    if [ "$profile" = yd ] || [ "$profile" = panel ]; then
        install -m 644 "$dir/hub_program.elf" "artifacts/$name.elf"
        sha256sum "artifacts/$name.uf2" | cut -d" " -f1 > "artifacts/$name.uf2.sha256"
    fi
fi
