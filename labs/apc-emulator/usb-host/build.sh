#!/usr/bin/env bash
# Build-only alternative for the native USB host role on the Pico boards or Waveshare 34641.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${FW_RESULTS:?Set FW_RESULTS to a private build directory}"
: "${PICO_TINYUSB_PATH:?Use a TinyUSB revision with MIDI host support}"
out="$FW_RESULTS"
mkdir -p "$out" artifacts
# Use the exact tables that shipped with this editable project.
node --input-type=module - "$out" <<'NODE'
import {readFileSync,writeFileSync} from "node:fs";
import {join} from "node:path";
const {files}=JSON.parse(readFileSync("web/standard/usb/project.json"));
for(const name of ["tables.hpp","patches.hpp","minimidi.hpp","kit.hpp","drums.hpp"])writeFileSync(join(process.argv[2],name),files[name]);
for(const name of ["engine.hpp","instrument.hpp"])
  if(readFileSync("web/standard/usb/"+name,"utf8")!==files[name])
    throw Error("Run node tests/usb-build.mjs to update "+name+" in the project");
NODE
g++ -std=c++20 -O1 -g -DMM_FORMAT=1 -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti \
  -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all \
  -Iweb/standard/{usb,native} -I"$out" -I../patchbay/include -I../sequencer/include \
  usb-host/test.cpp ../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp \
  -o "$out/usb-host-test"
"$out/usb-host-test"
for board in pico pico2 waveshare_rp2350_usb_c; do
  dir="$out/host-$board"
  cmake -S usb-host -B "$dir" -G Ninja -DPICO_BOARD="$board" \
    -DPICO_TINYUSB_PATH="$PICO_TINYUSB_PATH" -DPROJECT_HEADERS="$out" -DCMAKE_BUILD_TYPE=Release
  cmake --build "$dir" -j4
  arm-none-eabi-size "$dir/apc_host.elf"
  if [[ $board == waveshare_rp2350_usb_c ]]; then
    install -m644 "$dir/apc_host.uf2" web/standard/usb/apc-standalone-waveshare-rp2350-usb-c.uf2
    continue
  fi
  install -m644 "$dir/apc_host.uf2" "web/standard/usb/apc-host-$board.uf2"
  install -m644 "$dir/apc_host.uf2" "artifacts/APC-Host-$board.uf2"
done
