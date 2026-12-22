#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
git -C ../.. archive 274649dc384f labs/mmedia/r134 labs/mmedia/r142 labs/dsp-vm/sampler/{crc,player}.hpp | tar -xf - -C "$work"
git -C ../.. archive e39b2fb44d33 labs/object-store/r138/fixture.hpp | tar -xf - -C "$work"
/opt/emsdk/upstream/emscripten/em++ -std=c++17 -Oz -fno-exceptions -fno-rtti \
  -Werror -Wall -Wextra -I"$work/labs/object-store/r138" -I"$work/labs/dsp-vm" -I"$work/labs/mmedia/r134" -DR134_SMALL -DR14 -I"$work/labs/mmedia/r142" -DR12_PAGES=64 \
  -sSTANDALONE_WASM=1 -sFILESYSTEM=0 --no-entry -sSTACK_SIZE=65536 -sINITIAL_MEMORY=8388608 \
  r139/reference.cpp -o "$work/reader.wasm"
echo '// Generated from reference.cpp and R142 by bash r139/wasm.sh.'
printf 'export default "'
base64 -w0 "$work/reader.wasm"
echo '";'
