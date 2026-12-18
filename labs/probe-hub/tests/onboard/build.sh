#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
variant=${1:-hub}
case "$variant" in hub|led|pio1) ;; *) exit 2;; esac
dir=build/onboard-$variant
dep=${DEBUGPROBE_PATH:-/reference/debugprobe}
test "$(git -C "$dep" rev-parse HEAD)" = 39e3c8d15ba36cd607a276d7dfe23bde03e88be0
test "$(git -c safe.directory='*' -C "$PICO_SDK_PATH" rev-parse HEAD)" = bddd20f928ce76142793bef434d4f75f4af6e433
test "$(git -c safe.directory='*' -C "$PICO_SDK_PATH/lib/tinyusb" rev-parse HEAD)" = 86ad6e56c1700e85f1c5678607a762cfe3aa2f47
rev=$(git log -1 --format=%h --abbrev=12 -- src tests/onboard)
cmake -S tests/onboard -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DVARIANT="$variant" -DHUB_REV="$rev" -DDEBUGPROBE_PATH="$dep"
cmake --build "$dir" --target onboard -j8
arm-none-eabi-size "$dir"/onboard.elf
arm-none-eabi-nm "$dir"/onboard.elf >"$dir"/symbols.txt
grep -q '20040000 .* mailbox$' "$dir"/symbols.txt
grep -q ' T __wrap_rom_reset_usb_boot$' "$dir"/symbols.txt
! grep -Eq ' (dcd_rp2040_irq|rp2040_usb_init|rom_reset_usb_boot)$' "$dir"/symbols.txt || exit 1
