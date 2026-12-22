#!/usr/bin/env bash
# Build in an isolated tree. No USB access.
set -euo pipefail
cd "$(dirname "$0")"
d=$(realpath -m "$1")
x="$d/labs/usb-descriptors"
s="$d/sd"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e "$stop" && ! -L "$stop" ]]
if [[ ${2:-} != fast ]]; then
 mkdir -p "$s"
 git -C ../../.. archive fa339be35984 LICENSE labs/usb-descriptors | tar -xf - -C "$d"
 if [[ ${2:-} != baseline ]]; then
   git -C ../../.. archive a651c54991da labs/audio-buffers/r120 | tar -xf - -C "$d"
   mkdir -p "$d/pio"
   git -C "${PROBE_CACHE:-/workspace/labs/probe-hub/labs/probe-hub/build}/Pico-PIO-USB" archive b186e36bea0f3bcc2ee94ca1fa81e7f71281443a | tar -xf - -C "$d/pio"
   git -C ../../.. archive 025cbda2b334 labs/usb-descriptors/r96/host.hpp | tar -xf - -C "$d"
   cp "$d/target.h" "$s"
   (cd ../r139 && source <(sed '/^cd /d; /^cmake /,$d' build.sh) "$s" read)
   python3 adapt.py "$d"
 fi
 (cd "$x" && make studio-pack)
 cmake -G Ninja -S "$x/firmware" -B "$d/build" -DPICO_BOARD=pico -DPICO_PIO_USB_PATH="$d/pio" -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DMM_ENGINE="$x/studio" -DMM_DUET=ON -DMM_ENSEMBLE=ON -DMM_STUDIO=ON -DR88=guard -DR146="$PWD" -DSD="$s"
fi
cmake --build "$d/build" --parallel 6
elf="$d/build/mm_usb.elf"
arm-none-eabi-size "$elf"
arm-none-eabi-nm "$elf" > "$d/symbols"
if grep -E ' (disk_write|f_write|sd_program|f_mkdir)$' "$d/symbols"; then exit 1; fi
grep -E ' (__flash_binary_(start|end)|__Stack(Bottom|Top)|__bss_end__)$' "$d/symbols"
sha256sum "$d/build/mm_usb.uf2"
if [[ ${2:-} != baseline ]]; then
 grep -q '^20040000 .* __StackBottom$' "$d/symbols"
 grep -q '^20042000 .* __StackTop$' "$d/symbols"
 grep -q '^20040000 .* __StackLimit$' "$d/symbols"
fi
