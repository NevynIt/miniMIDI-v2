#!/usr/bin/env bash
# Local sources only. All generated files go in the supplied directory.
set -euo pipefail
cd "$(dirname "$0")"
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
b=$(realpath -m "$1")
mkdir -p "$b"
git -C ../../.. archive 8894d7718588 labs/mmedia/r134 | tar -xf - -C "$b"
git -C ../../.. archive 7abeff13487f labs/dsp-vm/sampler/{crc,player}.hpp | tar -xf - -C "$b"
git -C ../../.. archive 554af8265ca5 labs/stack-boot/r137 | tar -xf - -C "$b"
cp "${PICO_SDK_PATH:-/opt/pico-sdk}"/lib/tinyusb/lib/fatfs/source/{ff.h,ff.c,ffconf.h,diskio.h,ffunicode.c} "$b"
sed -i -E 's/^(#define FF_LFN_UNICODE).*/\1 2/;s/^(#define FF_LFN_BUF).*/\1 765/;s/^(#define FF_FS_RPATH).*/\1 0/;s/^(#define FF_VOLUMES).*/\1 1/;s/^(#define FF_FS_TINY).*/\1 1/;s/^(#define FF_USE_LABEL).*/\1 1/;s/^(#define FF_NORTC_YEAR).*/\1 2026/;s/^(#define FF_NORTC_MON).*/\1 12/;s/^(#define FF_NORTC_MDAY).*/\1 22/' "$b/ffconf.h"
