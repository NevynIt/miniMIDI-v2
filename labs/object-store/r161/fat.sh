#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=$1
mkdir -p "$d/fat"
cp "${PICO_SDK_PATH:-/opt/pico-sdk}"/lib/tinyusb/lib/fatfs/{LICENSE.txt,source/{ff.h,ff.c,ffconf.h,diskio.h,ffunicode.c}} "$d/fat"
b="$d/fat"
sed -i -E 's/^(#define FF_LFN_UNICODE).*/\1 2/;s/^(#define FF_LFN_BUF).*/\1 765/;s/^(#define FF_FS_RPATH).*/\1 0/;s/^(#define FF_VOLUMES).*/\1 1/;s/^(#define FF_FS_TINY).*/\1 1/;s/^(#define FF_USE_LABEL).*/\1 1/;s/^(#define FF_NORTC_YEAR).*/\1 2026/;s/^(#define FF_NORTC_MON).*/\1 12/;s/^(#define FF_NORTC_MDAY).*/\1 22/' "$b/ffconf.h"
