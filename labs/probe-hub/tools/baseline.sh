#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
dep=${DEBUGPROBE_PATH:-/reference/debugprobe}
# Keep the original snapshot's build date for the pinned recovery digest.
export SOURCE_DATE_EPOCH=1797584679
test "$(git -C "$dep" rev-parse HEAD)" = 39e3c8d15ba36cd607a276d7dfe23bde03e88be0
test "$(git -C "$dep/freertos" rev-parse HEAD)" = 682f0515c984da0ef283b12e99791e5ab7b41034
test "$(git -c safe.directory='*' -C "$PICO_SDK_PATH" rev-parse HEAD)" = bddd20f928ce76142793bef434d4f75f4af6e433
test "$(git -c safe.directory='*' -C "$PICO_SDK_PATH/lib/tinyusb" rev-parse HEAD)" = 86ad6e56c1700e85f1c5678607a762cfe3aa2f47
cmake -G Ninja -S "$dep" -B build/baseline -DDEBUG_ON_PICO=ON -DPICO_BOARD=pico
GIT_DIR="$(git -C "$dep" rev-parse --absolute-git-dir)" cmake --build build/baseline -j8
mkdir -p artifacts/baseline
cp build/baseline/debugprobe_on_pico.uf2 artifacts/baseline/debugprobe-v2.3.1-pico.uf2
arm-none-eabi-size build/baseline/debugprobe_on_pico.elf
