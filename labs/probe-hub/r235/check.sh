#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
F=/mnt/data/Firmware
(cd "$F"; sha256sum --quiet -c "$OLDPWD/pins"; for n in R210 R211; do (cd "$n"; sha256sum --quiet -c SHA256SUMS); done)
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
git -C /workspace/labs/apc-emulator show 73a793162773899510984174c7f01b19b13f965a:labs/apc-emulator/r135/r113/oled.hpp > "$d/oled.hpp"
cc -std=c11 -I"$F/R210/include" "$F/R210/"{control,demo}.c -o "$d/input"
"$d/input" > "$d/events"
cmp "$F/R210/golden.csv" "$d/events"
cc -std=c11 -c "$F/R211/pixel.c" -o "$d/pixel.o"
g++ -std=c++17 -I"$F/R211" -I"$d" replay.cpp "$d/pixel.o" -o "$d/view"
for n in stop panic unlock; do
 mode=0; if [[ $n == panic ]]; then mode=1; fi
 "$d/view" "$mode" < "$n.hex" > "$d/$n"
done
cmp "$d/stop" "$d/unlock"
python3 trace.py "$d" > "$d/out"
cmp golden.txt "$d/out"
head -3 "$d/out"
