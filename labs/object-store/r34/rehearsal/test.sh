#!/bin/bash
# Use only the temporary directory created by run.sh. No target access.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$1"
mkdir simulation
cd simulation
cp ../ext/readonly/{ff.c,ff.h,ffconf.h,ffunicode.c,diskio.h} .
sed -i 's/^#define FF_FS_READONLY 1$/#define FF_FS_READONLY 0/' ffconf.h
opts=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all)
cc "${opts[@]}" -c ff.c ffunicode.c
c++ "${opts[@]}" -no-pie -std=c++17 -I. "$here/sim.cpp" ff.o ffunicode.o -o sim
cd ..
timeout 5s simulation/sim exists
timeout 5s simulation/sim mirror
timeout 5s simulation/sim corrupt
timeout 5s simulation/sim
