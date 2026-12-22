#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
shopt -s nullglob
input_dir=$(realpath "$1")
cd build
tar --sort=name --owner=0 --group=0 --mtime=@1797897600 -czf "$input_dir/dependencies.tar.gz" \
  tiny pio/{src,CMakeLists.txt,LICENSE} \
  inputs/{*.hpp,*.h,*.c,*.pio,*.inc} inputs/{r112,r135,r157,r66,performance,runtime} \
  inputs/usb-host/{audio.hpp,inventory.hpp,patchbay.hpp,router.hpp,GRIDPICO-LICENSE} \
  inputs/src/full_speed.hpp
