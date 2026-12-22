#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
b=$PWD/build/r97/base/labs
g++ -std=c++20 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -g -O1 -no-pie \
  -fsanitize=address,undefined -fno-sanitize-recover=all -DPATCHBAY_FIXED16 \
  -I"$b"/apc-emulator/{performance,build/live} -I"$b"/{patchbay,sequencer}/include \
  r97/check.cpp "$b"/patchbay/src/engine.cpp "$b"/sequencer/src/{editor,player,transport,record}.cpp \
  -o build/r97/native
build/r97/native
