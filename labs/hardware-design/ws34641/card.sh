#!/bin/bash
# R138 read-only SPI driver and the FatFs source bundled in the local Pico SDK.
set -euo pipefail
out="$1"
mkdir -p "$out/labs/stack-boot/r137"
cp ../../stack-boot/r137/{card.c,prepare.py,reader.h} "$out/labs/stack-boot/r137/"
cp "$PICO_SDK_PATH"/lib/tinyusb/lib/fatfs/source/{ff.h,ff.c,ffconf.h,diskio.h,ffunicode.c} "$out"
sed -i -E 's/^(#define FF_LFN_UNICODE).*/\1 2/;s/^(#define FF_LFN_BUF).*/\1 765/;s/^(#define FF_FS_RPATH).*/\1 0/;s/^(#define FF_VOLUMES).*/\1 1/;s/^(#define FF_FS_TINY).*/\1 1/;s/^(#define FF_FS_EXFAT).*/\1 1/;s/^(#define FF_FS_MINIMIZE).*/\1 0/' "$out/ffconf.h"
python3 -B ../../object-store/r138/pi/prepare.py "$out" read
grep -q '^#define FF_FS_READONLY 1' "$out/ffconf.h"
