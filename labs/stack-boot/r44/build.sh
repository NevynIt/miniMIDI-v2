#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
bash ../r73/check.sh
mkdir -p build
git show 0bf8326e4251:labs/lua-runtime/vendor/lua-5.4.8.tar.gz >build/lua.tar.gz
echo '4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae  build/lua.tar.gz' | sha256sum -c
tar xzf build/lua.tar.gz -C build
for n in wire.cpp wire.hpp; do git show 8a55cc207fbd:labs/audio-buffers/r42/$n >build/$n; done
git show 8a55cc207fbd:labs/probe-hub/experiments/transport.pio >build/transport.pio
python3 -B prepare.py
cmake -G Ninja -B build -DPICO_BOARD=pico -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build --target resident -j6
arm-none-eabi-size build/resident.elf
python3 -B prepare.py pack
