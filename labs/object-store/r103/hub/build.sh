#!/usr/bin/env bash
# Build only. Pinned R131 USB setup, no SD, host audio or microphone drivers.
set -euo pipefail
cd "$(dirname "$0")"
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
export SOURCE_DATE_EPOCH=1797811200
b=$(realpath -m "$1")
m=$2
case "$m" in scan|stage|full|halo) ;; *) exit 2;; esac
mkdir -p "$b/$m" "$b/kit" "$b/source"
cache=${PROBE_CACHE:-/workspace/labs/probe-hub/labs/probe-hub/build}
extract() {
  if [[ ! -e "$b/$1/$2" ]]; then
    mkdir -p "$b/$1"
    git -C "$cache/$1" archive "$2" | tar -xf - -C "$b/$1"
    touch "$b/$1/$2"
  fi
}
extract tinyusb-next dae3f9a366bfcddbf9dcf1b48d7500286a849539
extract Pico-PIO-USB b186e36bea0f3bcc2ee94ca1fa81e7f71281443a
git show fc39c392808d:labs/probe-hub/r95/usb.hpp | sed '/^\/\/ No downstream/,$d;s/miniMIDI R95/miniMIDI R103/' > "$b/cdc.hpp"
git show fc39c392808d:labs/probe-hub/r95/tusb_config.h > "$b/tusb_config.h"
printf '\n#define CFG_TUH_MSC 1\n#define CFG_TUH_MSC_MAXLUN 1\n' >> "$b/tusb_config.h"
git show afd6c8664313:labs/mmedia/r98/mmb1.hpp > "$b/kit/mmb1.hpp"
git show 64061fdd9210:labs/apc-emulator/r101/r99/player.hpp > "$b/kit/player.hpp"
git -C ../../../.. archive afd6c8664313 labs/mmedia/r98/stage | tar -xf - -C "$b/source" --warning=no-unknown-keyword
python3 ../../usb-bank/pack.py "$b" "$PICO_SDK_PATH" > "$b/kit/parts.txt"
cp "$b"/{ff.h,ff.c,diskio.h,ffunicode.c} "$b/$m/"
ro=1
if [[ $m == stage ]]; then ro=0; fi
sed -E "s/^#define FF_FS_READONLY 1/#define FF_FS_READONLY $ro/;s/^#define FF_USE_LABEL[[:space:]]+0/#define FF_USE_LABEL 1/;s/^#define FF_FS_MINIMIZE 3/#define FF_FS_MINIMIZE 0/;s/^#define FF_MAX_LFN 64/#define FF_MAX_LFN 255/" "$b/ffconf.h" > "$b/$m/ffconf.h"
if [[ $m == stage ]]; then python3 stage.py "$b"; fi
(cmake -S . -B "$b/build-$m" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCACHE="$b" -DMODE="$m" -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
  -DPICO_TINYUSB_PATH="$b/tinyusb-next" -DPICO_PIO_USB_PATH="$b/Pico-PIO-USB" &&
 cmake --build "$b/build-$m" --target usb103 -j5) > "$b/$m.log" 2>&1 || {
    grep -E 'error:|failed|overflowed|undefined reference|Error' "$b/$m.log" | tail -14; exit 1; }
arm-none-eabi-size "$b/build-$m/usb103.elf"
arm-none-eabi-nm "$b/build-$m/usb103.elf" > "$b/$m.syms"
if [[ $m != stage ]]; then
   ! grep -Eq ' (tuh_msc_write10|f_write|disk_write)$' "$b/$m.syms" || exit 1
fi
sha256sum "$b/build-$m/usb103.uf2"
