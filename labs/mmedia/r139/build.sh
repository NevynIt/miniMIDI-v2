#!/usr/bin/env bash
# Local, pinned inputs only. No transport or device discovery.
set -euo pipefail
cd "$(dirname "$0")"
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e "$stop" && ! -L "$stop" ]] || exit 97
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk} SOURCE_DATE_EPOCH=1797897600
b=$(realpath -m "$1")
mode=${2:-read}
test -f "$b/target.h"
prep=0
case "$mode" in
 read) ;;
 stage) test -f "$b/authorization.h"; prep=1 ;;
 *) exit 2 ;;
esac
for spec in 'e39b2fb44d33 labs/object-store/r138' '554af8265ca5 labs/stack-boot/r137' '274649dc384f labs/mmedia/r134 labs/mmedia/r142 labs/dsp-vm/sampler'; do
 git -C ../../.. archive $spec | tar -xf - -C "$b"
done
cp "${PICO_SDK_PATH:-/opt/pico-sdk}"/lib/tinyusb/lib/fatfs/source/{ff.h,ff.c,ffconf.h,diskio.h,ffunicode.c} "$b"
sed -i -E 's/^(#define FF_LFN_UNICODE).*/\1 2/;s/^(#define FF_LFN_BUF).*/\1 765/;s/^(#define FF_FS_RPATH).*/\1 0/;s/^(#define FF_VOLUMES).*/\1 1/;s/^(#define FF_FS_TINY).*/\1 1/;s/^(#define FF_USE_LABEL).*/\1 1/;s/^(#define FF_NORTC_YEAR).*/\1 2026/;s/^(#define FF_NORTC_MON).*/\1 12/;s/^(#define FF_NORTC_MDAY).*/\1 22/' "$b/ffconf.h"
python3 -B "$b/labs/object-store/r138/pi/prepare.py" "$b" "$mode"
python3 -B adapt.py "$b" "$mode"
cmake -S . -B "$b/cmake" -G Ninja -DINPUT="$b" -DPREPARE="$prep" -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON > "$b/link.log" 2>&1
cmake --build "$b/cmake" --target play139 -j5 >> "$b/link.log" 2>&1 || {
 grep -E 'error:|failed|overflowed|undefined reference|Error' "$b/link.log" | tail -20;exit 1; }
arm-none-eabi-size "$b/cmake/play139.elf"
arm-none-eabi-nm "$b/cmake/play139.elf" > "$b/symbols"
if [[ $mode == read ]] && grep -E ' (disk_write|f_write|sd_program|f_mkdir)$' "$b/symbols"; then exit 1; fi
grep -E ' (__flash_binary_(start|end)|__Stack(Bottom|Top)|__bss_end__)$' "$b/symbols"
sha256sum "$b/cmake/play139.uf2"
