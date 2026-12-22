#!/usr/bin/env bash
# Build only. No USB access.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e $stop && ! -L $stop ]]
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk} SOURCE_DATE_EPOCH=1797897600
b=$PWD/build/r136
[[ -e $b/PIN ]] || bash r136/build.sh flash
bash r101/build.sh prepare
dir=$PWD/build/r110
mkdir -p "$dir"
sed 's/"miniMIDI R136"/"APC Live R110"/' "$b/cdc.hpp" >"$dir/cdc.hpp"
sed 's/#include "cdc.hpp"/#include <cdc.hpp>/' "$b/transport.inc" >"$dir/transport.inc"
if [[ -f $dir/build.ninja && r110/fast.py -nt $dir/alpha.elf ]]; then cmake --build "$dir" --target clean; fi
(cmake -S r110 -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCACHE112="$b" -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DPICO_TINYUSB_PATH="$b/tiny" -DPICO_PIO_USB_PATH="$b/pio" && cmake --build "$dir" -j6) > "$dir.log" 2>&1 || { grep -E 'error:|failed|overflowed|undefined reference|Error' "$dir.log" | cut -c1-210 | head -25; exit 1; }
arm-none-eabi-size "$dir/alpha.elf"
arm-none-eabi-nm "$dir/alpha.elf" > "$dir/syms"
! grep -Eq ' (spi_init|i2s_|tuh_msc_write10|disk_write)' "$dir/syms" || exit 1
sha256sum "$dir/alpha.uf2"
