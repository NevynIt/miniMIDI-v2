#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
test ! -e /tmp/minimidi-watch-20261219/STOP
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
mkdir -p build
(cd ../r144 && bash pins.sh && bash arm.sh >build/arm.new && bash native.sh >build/native.new)
here=$PWD
(
 cd ../r144/build
 source r119/flags.sh
 g++ -std=c++20 -O2 -I"$here/build" "${flags[@]}" -I../../r104 ../sim.cpp "${live[@]}" -o "$here/build/lean"
)
build/lean >build/native.txt
diff -u ../r144/results/native.txt build/native.txt
diff -u ../r144/results/native.txt ../r144/build/native.new
mkdir -p build/images
cp ../r144/build/r9_weact/q_A.uf2 ../r144/build/pico/q_?.uf2 build/images/
(cd build/images && sha256sum -c ../../results/SHA256SUMS)
