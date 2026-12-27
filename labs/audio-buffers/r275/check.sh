#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source env.sh
d=/mnt/data/Firmware
(cd "$d";sha256sum -c "$OLDPWD/pins";for i in R204 R207 R271;do (cd "$i";sha256sum --quiet -c SHA256SUMS);done)
bash build.sh
sha256sum build/load.bin m??.json
python3 -B report.py
gcc -std=c11 -O2 -Wall -Werror -I$d/R204/include -I$d/R207 windows.c $d/R207/memory.c -o build/windows
build/windows
if test -e profile.json;then diff -u profile.json build/profile.json;fi
