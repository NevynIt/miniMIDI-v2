#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=/mnt/data/Firmware
(cd "$d";sha256sum -c "$OLDPWD/pins";for i in R204 R206 R207 R219 R271 R280;do (cd "$i";sha256sum --quiet -c SHA256SUMS);done)
for lead in 1 2;do
 bash build.sh $lead
 sha256sum build/{a,c}.bin lead$lead.json
done
gcc -O2 -std=c11 -Wall -Werror -I$d/R204/include -I$d/R206 -I$d/R207 -I$d/R219 replay.c $d/R{206/clock,207/memory,219/audio}.c -o build/replay
python3 -B verify.py
