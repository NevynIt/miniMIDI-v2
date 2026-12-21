#!/usr/bin/env bash
# Stage the actual APC tree in our ignored build directory. Never use a peer's edits.
set -euo pipefail
cd "$(dirname "$0")/.."
base=7abeff13487f99edf4a90ba75ce760a6afa2f92e
b=$PWD/build/r97/base
mkdir -p "$b"
git -C ../.. archive "$base" \
  labs/apc-emulator/{performance,web/live,web/preview.js,web/apc-key-25.js,r66/files.hpp,r68/drums.hpp} \
  labs/{patchbay,sequencer}/{src,include} labs/usb-descriptors/{pico-drive,r50/tusb_config.h,r80/weact_r80.h,src} \
  labs/lua-runtime/vendor/lua-5.4.8.tar.gz | tar -xf - -C "$b"
cd "$b/labs/apc-emulator"
mkdir -p build/live
record=$(bash performance/roles.sh)
[[ $record =~ ^ROLES\ [0-7]{64}$ ]]
printf 'inline constexpr char kitDefinition[] = "%s";\n' "$record" >build/live/kit_roles.inc
