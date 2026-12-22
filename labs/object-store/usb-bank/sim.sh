#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
b=$(realpath "$1")
stop=/tmp/minimidi-watch-20261219/STOP
test ! -e "$stop" && test ! -L "$stop"
ulimit -c 0
python3 pack.py "$b" "${PICO_SDK_PATH:-/opt/pico-sdk}"
bash memory.sh "$b"
python3 controller.py "$b"
a=$b/source/labs/apc-emulator
u=$b/source/labs/usb-descriptors
t=$a/build/live/tinyusb-next/src
flags=(-I"$b" -I"$a/build/r101" -I"$a/r101/r99" -isystem "$t" -I"$t/host" -I"$u/r96/sim" -I"$u/build"
       -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -ffunction-sections -fdata-sections)
obj=()
for file in "$t"/{tusb,common/tusb_fifo,host/usbh,class/midi/midi_host,class/msc/msc_host}.c \
    "$a/build/r101/safe/via.c" "$b"/{ff,ffunicode}.c; do
  name="$b/$(basename "$file").o"
  gcc -std=gnu11 "${flags[@]}" -c "$file" -o "$name"
  obj+=("$name")
done
music=(-I"$a/../patchbay/include" -I"$a/../sequencer/include" -DAPC_LIVE_SAMPLES=1 -DAPC_R105=1 -DPATCHBAY_FIXED16=1)
for src in "$a/r105/show.cpp" "$a"/../patchbay/src/engine.cpp "$a"/../sequencer/src/{editor,player,transport,record}.cpp; do
    name="$b/$(basename "$src").o"
    g++ -std=c++20 "${flags[@]}" "${music[@]}" -c "$src" -o "$name"
    obj+=("$name")
done
echo 'Mode Case      Bank    ms Req Sec Max MIDI LEDs Halo48k'
for mode in FULL HALO_ONLY; do
    g++ -std=c++20 "${flags[@]}" -D"$mode" -no-pie -Wl,--gc-sections sim.cpp "${obj[@]}" -o "$b/$mode"
    for test in good late absent other noindex truncated corrupt short badtag pull timeout budget; do
        test ! -e "$stop" && test ! -L "$stop"
        timeout 10s "$b/$mode" "$b/fixture.img" "$test"
    done
    for kind in fat32 exfat; do
        timeout 10s "$b/$mode" "$b/$kind.img" "$kind"
    done
done
