#!/bin/bash
# Offline only. Each configuration has its own generated sources.
set -euo pipefail
cd "$(dirname "$0")"
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e $stop && ! -L $stop ]]
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk} SOURCE_DATE_EPOCH=1797897600
mode=$2
case "$mode" in audit|save|files|prepare|player|library|base) ;; *) exit 2;; esac
b=$(realpath -m "$1/$mode")
mkdir -p "$b"/{tiny,ada}
cache=${PROBE_CACHE:-/workspace/labs/probe-hub/labs/probe-hub/build}
git -C "$cache/tinyusb-next" archive dae3f9a366bfcddbf9dcf1b48d7500286a849539 |tar xC "$b/tiny"
tar=${ADA_ARCHIVE:-/workspace/labs/usb-descriptors/labs/usb-descriptors/build/r112/vendor/399479837efcc835a807a9d25c0e86a5b93ef5b8.tgz}
echo "69564cf94b9b6e4705e9f996a1a9603fa4dbdd36f69ed94a896d0b127eeda14e  $tar" | sha256sum -c
tar xf "$tar" --strip-components=1 -C "$b/ada"
for spec in 'e39b2fb44d33 labs/object-store/r138 labs/object-store/r103' 'e8289ff0df80 labs/usb-descriptors/r112 labs/usb-descriptors/r102 labs/usb-descriptors/r96' '4d5226ef6dd7 labs/mmedia/r139' 'e9a77aa56f21 labs/dsp-vm/r133/msc.py'; do
 git -C ../../.. archive $spec |tar xC "$b"
done
git show e39b2fb44d33:labs/object-store/r138/prepare.sh | cmp - ../r138/prepare.sh
bash ../r138/prepare.sh "$b"
case "$mode" in prepare|player|library|base)
 git -C ../../.. archive 274649dc384f labs/mmedia/{r134,r142} labs/dsp-vm/sampler |tar xC "$b";;
esac
git show fc39c392808d:labs/probe-hub/r95/usb.hpp |sed '/^\/\/ No downstream/,$d;s/miniMIDI R95/miniMIDI R140/' > "$b/cdc.hpp"
git show afd6c8664313:labs/mmedia/r98/mmb1.hpp > "$b/mmb1.hpp"
cp "$b/labs/usb-descriptors/r102/tusb_config.h" "$b/"
printf '\n#define CFG_TUH_MSC 1\n#define CFG_TUH_MSC_MAXLUN 1\n' >> "$b/tusb_config.h"
python3 -B adapt.py "$b" "$mode"
kind=${3:-no_flash}
(cmake -S . -B "$b/$kind" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCACHE="$b" -DMODE="$mode" -DKIND="$kind" -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DPICO_TINYUSB_PATH="$b/tiny" -DPICO_PIO_USB_PATH="$b/ada" &&
 cmake --build "$b/$kind" --target usb140 -j5) > "$b/$kind.log" 2>&1 || {
 grep -E 'error:|failed|overflowed|undefined reference|Error' "$b/$kind.log" |tail -15; exit 1; }
arm-none-eabi-size "$b/$kind/usb140.elf"
arm-none-eabi-nm "$b/$kind/usb140.elf" > "$b/$kind.syms"
case "$mode" in files|player|library|audit) ! grep -Eq ' (tuh_msc_write10|f_write|disk_write)$' "$b/$kind.syms" || exit 1;; esac
sha256sum "$b/$kind/usb140.uf2"
