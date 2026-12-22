#!/usr/bin/env bash
# Run after build.sh. No USB client, physical media, ALSA interface or probe.
set -euo pipefail
cd "$(dirname "$0")"
stop=/tmp/minimidi-watch-20261219/STOP
check_request() { [[ ! -e "$stop" && ! -L "$stop" ]] || { echo STOP; exit 97; }; }
check_request
export PYTHONDONTWRITEBYTECODE=1
export PLAYWRIGHT_BROWSERS_PATH=${PLAYWRIGHT_BROWSERS_PATH:-/opt/playwright}
b=$(realpath "${1:?Supply the absolute directory used by build.sh}")
here="$PWD"
cmake -S sim -B "$b/host" -G Ninja -DCMAKE_BUILD_TYPE=Debug > "$b/host.config"
cmake --build "$b/host" -j4 > "$b/host.log" 2>&1 || { tail -n 40 "$b/host.log"; exit 1; }
cd "$b"
check_request
{
  host/partial
  host/card
  host/wire
  cmp flash-read.img drive_image.img
  cmp sd-read.img simcard.img
  check_request
  u=source/labs/usb-descriptors/pico-drive
  python3 "$u/check.py" flash-read.img flash
  dd if=sd-read.img of=sd-part.img skip=32 count=768 bs=512 status=none
  python3 "$u/check.py" sd-part.img card
  python3 "$here/verify.py"
  check_request
  node "$here/browser.cjs" "$b"
} | tee result.txt
