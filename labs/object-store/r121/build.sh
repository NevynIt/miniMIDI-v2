#!/bin/bash
# Offline only. Reuse the pinned R140 read-only R112 host build.
set -euo pipefail
cd "$(dirname "$0")"
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e $stop && ! -L $stop ]]
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk} SOURCE_DATE_EPOCH=1797897600
out=$(realpath -m "$1")
b=$out/audit
bash ../r140/build.sh "$out" audit
mkdir -p "$b/labs/usb-descriptors/build/r102"
git show fc39c392808d:labs/probe-hub/r131/handoff.json > "$b/labs/usb-descriptors/build/r102/rig.json"
git -C ../../.. archive 7abeff13487f labs/usb-descriptors/pico-drive/pack.py |tar xC "$b"
git -C ../../.. archive 3f43acb258aa labs/mmedia/r115 |tar xC "$b"
git -C ../../.. archive 3e51dc1857a7 labs/lua-runtime/vendor/lua-5.4.8.tar.gz labs/apc-emulator/{performance,r101,r66,r68} labs/{patchbay,sequencer}/{include,src} |tar xC "$b"
(cd "$b/labs/apc-emulator"; bash r101/build.sh prepare)
sed '/^#ifndef __wasm__/,$d' "$b/labs/mmedia/r115/alpha.cpp" > "$b/digital.cpp"
patch -s -d "$b/tiny" -p1 < ../r114/tinyusb.patch
python3 "$b/labs/usb-descriptors/pico-drive/pack.py" "$b/drive_image.h" ../r114/media/{START.HTM,RECOVER.TXT} --label MMLAUNCH
python3 image.py "$b" "$2"
sed -i 's/miniMIDI R140/miniMIDI R121/;s/DESCRIPTOR(1, 2,/DESCRIPTOR(1, 3,/;s/+ TUD_CDC_DESC_LEN,/+ TUD_CDC_DESC_LEN + TUD_MSC_DESC_LEN,/;s/0x82, 64)}/0x82, 64),TUD_MSC_DESCRIPTOR(2, 0, 3, 0x83, 64)}/' "$b/cdc.hpp"
sed -i 's/CDC_RX_BUFSIZE 256/CDC_RX_BUFSIZE 2048/' "$b/tusb_config.h"
printf '\n#define CFG_TUD_MSC 1\n#define CFG_TUD_MSC_EP_BUFSIZE 512\n' >> "$b/tusb_config.h"
# Keep the boot guard and host probe verbatim. Replace R140 commands.
sed -i '/^#include "drive.hpp"/,/^static void leave/{ /^static void leave/!d; }
 /if (!tusb_init(0/i\  bind_image();
 /static char cmd\[2\]/,$d' "$b/panel.cpp"
printf '  serve();\n  leave();\n}\n' >> "$b/panel.cpp"
sed -i '/^int main()/i #include "serve.hpp"' "$b/panel.cpp"
sed '1i extern bool r121_ready();
 s/(!lun || card.sectors)/(!lun || (card.sectors \&\& r121_ready()))/;s/Whole SD card   /NIGHT USB DEMO  /' ../r114/disk.cpp > "$b/lun.cpp"
for kind in sim curated; do
  cmake -S . -B "$b/$kind" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCACHE="$b" -DMODE="$kind" -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DPICO_TINYUSB_PATH="$b/tiny" -DPICO_PIO_USB_PATH="$b/ada" > "$b/$kind.log" 2>&1
  cmake --build "$b/$kind" --target usb121 -j5 >> "$b/$kind.log" 2>&1 || { grep -E 'error:|failed|overflowed|undefined reference|Error' "$b/$kind.log" |tail -15; exit 1; }
  arm-none-eabi-size "$b/$kind/usb121.elf"
  arm-none-eabi-nm "$b/$kind/usb121.elf" > "$b/$kind.syms"
  if grep -Eq ' (tuh_msc_write10|f_write|disk_write|i2s_init)$' "$b/$kind.syms"; then exit 1; fi
  sha256sum "$b/$kind/usb121.uf2"
done
