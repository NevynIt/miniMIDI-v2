#!/bin/bash
set -euo pipefail
ulimit -c 0
cd "$(dirname "$0")"
here=$PWD
: "${WORK:?Set WORK to an absolute scratch directory}"
root=$WORK/inputs
io=$root/R163
v=$root/R164
cd "$v"
source flags.sh
compiler=(g++ -std=c++20 -Wall -Wextra -DCROSSING_SMALL -DMM179_PAGES=2 -O2 -I"$here" -I"$root/fat" -I"$root/R162" -I"$io" -I"$io/build/inputs" -I"$io/build/inputs/r112" -Iruntime/vendor/r158 -Iruntime -Iruntime/vendor/r160 -Ireference -DR163_BOARD=0 -DR163_REPLAY)
if [[ ${SAN:-0} == 1 ]]; then
 compiler+=(-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie)
fi
(cd build && python3 "$here/instrument.py" "$root")
cp "$here/check.cpp" build/
gcc -O2 -c "$root/fat/ff.c" -o build/ff.o
"${compiler[@]}" build/check.cpp "${src[@]}" build/ff.o -o build/check165
build/check165 "$root/snapshot.img"
build/check165 "$root/snapshot.img" "${CROSSING:-/mnt/data/Crossing-1.5}/R178/gold/take.pcm"
