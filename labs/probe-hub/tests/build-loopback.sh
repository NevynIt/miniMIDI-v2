#!/usr/bin/env bash
# USB stress harness for the Zero. No external serial pads or production artifact.
set -euo pipefail
cd "$(dirname "$0")/.."
sdk=${PICO_SDK_PATH:?set PICO_SDK_PATH}
dep=${DEBUGPROBE_PATH:-/reference/debugprobe}
test "$(git -c safe.directory='*' -C "$sdk" rev-parse HEAD)" = bddd20f928ce76142793bef434d4f75f4af6e433
test "$(git -c safe.directory='*' -C "$sdk/lib/tinyusb" rev-parse HEAD)" = 86ad6e56c1700e85f1c5678607a762cfe3aa2f47
test "$(git -C "$dep" rev-parse HEAD)" = 39e3c8d15ba36cd607a276d7dfe23bde03e88be0
dir=build/zero-loopback
rev=$(git log -1 --format=%h --abbrev=12 -- CMakeLists.txt src tests/build-loopback.sh)
export SOURCE_DATE_EPOCH=$(git show -s --format=%ct "$rev")
cmake -G Ninja -B "$dir" -S . -DPICO_BOARD=waveshare_rp2040_zero -DPROFILE=loopback \
    -DHUB_REV="$rev" -DDEBUGPROBE_PATH="$dep" -DCMAKE_BUILD_TYPE=Release
cmake --build "$dir" -j8
python3 tests/check_usb.py "$dir/hub_program.elf"
sha256sum "$dir/hub_program.uf2" | cut -d' ' -f1 > "$dir/hub_program.uf2.sha256"
