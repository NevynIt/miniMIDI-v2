#!/usr/bin/env bash
# Run after r127/check.sh. Reuse its sanitized, pinned TinyUSB objects.
set -euo pipefail
cd "$(dirname "$0")/.."
b=build/r127
mkdir -p build/r143
for role in A C; do
    test ! -e /tmp/minimidi-watch-20261219/STOP || exit 1
    index=0
    if [[ $role == C ]]; then index=2; fi
    g++ -std=c++20 -DR127_SIM -DR143_PAIRED -DR143_PANEL -DR127_ROLE=$index -Ir127 -I"$b/r120" -I"$b/$role" \
      -isystem "$b/tinyusb/src" -Wall -Wextra -Wformat=2 -Werror=format -g -O1 -no-pie \
      -ffunction-sections -fdata-sections -Wl,--gc-sections -fno-sanitize-recover=all -fsanitize=address,undefined \
      r143/node.cpp "$b"/{tusb,tusb_fifo,usbd,midi_device,cdc_device,audio_device}.c.o -o "build/r143/node-$role"
done
