#!/bin/bash
set -eu
cd "$(dirname "$0")"
d=${FIRMWARE:-/mnt/data/Firmware}
b=$(mktemp -d)
trap 'rm -rf "$b"' EXIT
gcc --version|head -1
grep -m1 'model name' /proc/cpuinfo
gcc -O3 -std=c11 -I"$d/R204/include" -I"$d/R207" -I"$d/R208" mix.c cost.c -o "$b/cost"
"$b/cost"
