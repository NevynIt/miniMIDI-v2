#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
ulimit -c 0
test ! -e /tmp/minimidi-watch-20261219/STOP || exit 1
b=build/r127
t=$b/tinyusb/src
flags=(-DR127_SIM -Ir127 -I"$b/r120" -isystem "$t" -g -O1 -fno-sanitize-recover=all -fsanitize=address,undefined -ffunction-sections -fdata-sections)
obj=()
for file in "$t"/{tusb,common/tusb_fifo,device/usbd,class/midi/midi_device,class/cdc/cdc_device,class/audio/audio_device}.c; do
    name="$b/$(basename "$file").o"
    gcc -std=gnu11 "${flags[@]}" -I"$b/A" -c "$file" -o "$name"
    obj+=("$name")
done
for role in A C; do
    index=0
    if [[ $role == C ]]; then index=2; fi
    g++ -std=c++20 -DR127_ROLE=$index -Wformat=2 -Werror=format "${flags[@]}" -I"$b/$role" -no-pie -Wl,--gc-sections r127/usb.cpp "${obj[@]}" -o "$b/driver$role"
    timeout 10s "$b/driver$role" "$role"
done
