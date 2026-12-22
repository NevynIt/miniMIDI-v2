#!/usr/bin/env bash
# Builds only. stage requires a private authorization header from preflight.
set -euo pipefail
cd "$(dirname "$0")"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk} SOURCE_DATE_EPOCH=1797897600
b=$(realpath -m "$1")
mode=${2:-read}
case "$mode" in read) ;; stage) test -f "$b/authorization.h";; *)exit 2;; esac
bash ../prepare.sh "$b"
python3 -B prepare.py "$b" "$mode"
(cmake -S . -B "$b/cmake" -G Ninja -DINPUT="$b" -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON && cmake --build "$b/cmake" --target files138 -j5) > "$b/link.log" 2>&1 || {
 grep -E 'error:|failed|overflowed|undefined reference|Error' "$b/link.log"|tail -20;exit 1; }
arm-none-eabi-size "$b/cmake/files138.elf"
arm-none-eabi-nm "$b/cmake/files138.elf" > "$b/symbols"
if [[ $mode == read ]] && grep -E ' (disk_write|f_write|sd_program|f_mkdir)$' "$b/symbols"; then exit 1; fi
sha256sum "$b/cmake/files138.uf2"
