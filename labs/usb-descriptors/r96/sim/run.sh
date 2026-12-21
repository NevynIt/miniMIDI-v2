#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop" && test ! -L "$stop"
ulimit -c 0
b=build/r96
live=$b/source/labs/apc-emulator/build/live
t=$b/tinyusb-next/src
flags=(-I"$live" -isystem "$t" -I"$t/host" -Ir96/sim -Ibuild/r79 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -ffunction-sections -fdata-sections)
obj=()
for file in "$t"/{tusb,common/tusb_fifo,host/usbh,class/midi/midi_host}.c "$live/enabled/via.c"; do
  name="$b/$(basename "$file").o"
  gcc -std=gnu11 "${flags[@]}" -c "$file" -o "$name"
  obj+=("$name")
done
g++ -std=c++20 "${flags[@]}" -no-pie -Wl,--gc-sections r96/sim/usb.cpp "${obj[@]}" -o "$b/driver"
timeout 10s "$b/driver"
