#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
pin=7abeff13487f99edf4a90ba75ce760a6afa2f92e
git -C ../.. archive "$pin" labs/dsp-vm/sampler/{crc,player}.hpp | tar -xf - -C "$work"
"${EMXX:-/opt/emsdk/upstream/emscripten/em++}" -std=c++17 -Oz -fno-exceptions -fno-rtti \
  -Werror -Wall -Wextra -I"$work/labs/dsp-vm" -DR134_SMALL -DR14 -DR12_PAGES=8 \
  -sSTANDALONE_WASM=1 -sFILESYSTEM=0 --no-entry -sSTACK_SIZE=65536 -sINITIAL_MEMORY=4194304 \
  r134/web.cpp -o "$work/reader.wasm"
echo '// Generated from web.cpp and R12 by bash r134/wasm.sh.'
printf 'export default "'
base64 -w0 "$work/reader.wasm"
echo '";'
